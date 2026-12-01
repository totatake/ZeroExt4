#include "ext4_vfs.h"
#include "../common/ext4_errno.h"
#include "../extent/extent_map.h"
#include "../extent/extent_walk.h"
#include "../overlay/overlay_vfs.h"
#include "../trace/perfetto_trace.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int ext4_vfs_standard_read_fallback_locked(ext4_vfs_ctx_t *ctx, ext2_ino_t ino,
                                                  void *buf, uint64_t offset,
                                                  uint32_t length, uint32_t *out_read) {
    ext2_file_t file = NULL;
    errcode_t retval;
    unsigned int got = 0;

    retval = ext2fs_file_open(ctx->fs, ino, 0, &file);
    if (retval == 0) {
        struct ext2_inode *inode = ext2fs_file_get_inode(file);
        if (LINUX_S_ISDIR(inode->i_mode)) {
            retval = EISDIR;
        } else {
            uint64_t isize = EXT2_I_SIZE(inode);
            if (offset >= isize) {
                got = 0;
            } else {
                uint64_t avail = isize - offset;
                unsigned int to_read = (avail < (uint64_t)length) ? (unsigned int)avail : (unsigned int)length;
                retval = ext2fs_file_llseek(file, offset, EXT2_SEEK_SET, NULL);
                if (retval == 0) {
                    retval = ext2fs_file_read(file, buf, to_read, &got);
                }
            }
        }
        ext2fs_file_close(file);
    }
    if (retval != 0) return ext4_errcode_to_errno(retval);
    *out_read = (uint32_t)got;
    return 0;
}

static int ext4_vfs_e2fsprogs_read(ext4_vfs_ctx_t *ctx, ext2_ino_t ino, void *buf,
                                   uint64_t offset, uint32_t length, uint32_t *out_read) {
    int rc;
    uint64_t t_vfs = ztrace_is_enabled() ? ztrace_now_qpc() : 0;
    ztrace_lock_guard_t lg = ztrace_srw_acquire_shared(
        &ctx->rwlock, "ctx->rwlock wait (S)", "ctx->rwlock hold (S)");

    EnterCriticalSection(&ctx->fs_lock);
    rc = ext4_vfs_standard_read_fallback_locked(ctx, ino, buf, offset, length, out_read);
    LeaveCriticalSection(&ctx->fs_lock);
    ztrace_srw_release_shared(&ctx->rwlock, &lg);

    if (t_vfs) {
        uint64_t end = ztrace_now_qpc();
        ztrace_record_complete("vfs", "ext2fs_file_read", t_vfs, end - t_vfs,
                               (uint64_t)ino, (uint64_t)(*out_read), (int64_t)rc, ZTRACE_ARGS_RW_OP);
    }
    return rc;
}

/* --rw-fast-io read path (Option B + Option C').
 * Layout resolution is delegated to the shared extent layer: one range-limited
 * ext4_extent_extract_range() pass builds a stack-backed ext4_extent_map_t that lives
 * only for this read sequence, and ext4_extent_pread_cached() performs I/O outside fs_lock. */
static int ext4_vfs_standard_read_extents(ext4_vfs_ctx_t *ctx, ext2_ino_t ino, void *buf,
                                          uint64_t offset, uint32_t length, uint32_t *out_read) {
    struct ext2_inode inode;
    ext4_extent_map_t map;
    ext4_extent_run_t inline_runs[8];
    errcode_t retval;
    uint64_t file_size;
    uint32_t want;
    int rc = 0;
    int fs_locked = 0;
    int map_init = 0;
    uint64_t t_vfs = ztrace_is_enabled() ? ztrace_now_qpc() : 0;
    ztrace_lock_guard_t lg = ztrace_srw_acquire_shared(
        &ctx->rwlock, "ctx->rwlock wait (S)", "ctx->rwlock hold (S)");

    EnterCriticalSection(&ctx->fs_lock);
    fs_locked = 1;

    memset(&inode, 0, sizeof(inode));
    retval = ext2fs_read_inode(ctx->fs, ino, &inode);
    if (retval != 0) {
        rc = ext4_errcode_to_errno(retval);
        goto out;
    }
    if (LINUX_S_ISDIR(inode.i_mode)) {
        rc = -EISDIR;
        goto out;
    }

    if (!ext4_extent_fast_io_supported(ctx->fs, &inode)) {
        rc = ext4_vfs_standard_read_fallback_locked(ctx, ino, buf, offset, length, out_read);
        goto out;
    }

    file_size = EXT2_I_SIZE(&inode);
    if (offset >= file_size) {
        *out_read = 0;
        rc = 0;
        goto out;
    }

    {
        uint64_t rem_file = file_size - offset;
        want = ((uint64_t)length < rem_file) ? length : (uint32_t)rem_file;
    }
    if (want == 0) {
        *out_read = 0;
        rc = 0;
        goto out;
    }

    /* Option B + C': range-limited stack-backed extraction under fs_lock (no second
     * read_inode, no heap allocs for <= 8 runs, and never registered in extent_cache). */
    rc = ext4_extent_extract_range(ctx->fs, ino, &inode, offset, want,
                                   &map, inline_runs, _countof(inline_runs));
    LeaveCriticalSection(&ctx->fs_lock);
    fs_locked = 0;
    if (rc != 0) {
        goto out;
    }
    map_init = 1;

    /* I/O runs outside fs_lock and through io_channel_read_blk64(), so the win32_io
     * block cache maintained by --rw-fast-io writes stays authoritative. */
    rc = ext4_extent_pread_cached(ctx->fs->io, &map, buf, offset, want, out_read);

out:
    if (fs_locked) {
        LeaveCriticalSection(&ctx->fs_lock);
    }
    ztrace_srw_release_shared(&ctx->rwlock, &lg);
    if (map_init) {
        ext4_extent_map_reset_stack(&map, inline_runs);
    }
    if (t_vfs) {
        uint64_t end = ztrace_now_qpc();
        ztrace_record_complete("vfs", "ext2fs_file_read", t_vfs, end - t_vfs,
                               (uint64_t)ino, (uint64_t)(*out_read), (int64_t)rc, ZTRACE_ARGS_RW_OP);
    }
    return rc;
}

int ext4_vfs_lower_read(ext4_vfs_ctx_t *ctx, ext2_ino_t ino, void *buf, uint64_t offset,
                        uint32_t length, uint32_t *out_read) {
    if (!ctx || !out_read || ino == 0) return -EINVAL;
    *out_read = 0;
    if (length == 0) return 0;
    if (!buf) return -EINVAL;

    if (ctx->enable_direct_io && ctx->lower_read_only && ctx->extent_cache) {
        ext4_extent_map_t *map = ext4_extent_cache_get(ctx->extent_cache, ino);
        int rc = 0;
        if (!map) {
            ztrace_lock_guard_t lg = ztrace_srw_acquire_shared(
                &ctx->rwlock, "ctx->rwlock wait (S)", "ctx->rwlock hold (S)");
            EnterCriticalSection(&ctx->fs_lock);
            rc = ext4_extent_extract(ctx->fs, ino, &map);
            LeaveCriticalSection(&ctx->fs_lock);
            ztrace_srw_release_shared(&ctx->rwlock, &lg);
            if (rc == 0 && map) {
                ext4_extent_cache_put(ctx->extent_cache, map);
            }
        }
        if (rc == 0 && map) {
            rc = ext4_extent_pread(ctx->fs->io, map, buf, offset, length, out_read);
            ext4_extent_map_release(map);
            return rc;
        }
        if (map) {
            ext4_extent_map_release(map);
        }
        if (rc == -EISDIR) {
            return rc;
        }
    }

    if (ctx->enable_rw_fast_io && !ctx->lower_read_only) {
        return ext4_vfs_standard_read_extents(ctx, ino, buf, offset, length, out_read);
    }

    return ext4_vfs_e2fsprogs_read(ctx, ino, buf, offset, length, out_read);
}

int ext4_vfs_read(ext4_vfs_ctx_t *ctx, ext2_ino_t ino, void *buf, uint64_t offset,
                  uint32_t length, uint32_t *out_read) {
    if (ctx && ctx->overlay) {
        return overlay_vfs_read(ctx, ino, buf, offset, length, out_read);
    }
    return ext4_vfs_lower_read(ctx, ino, buf, offset, length, out_read);
}

int ext4_vfs_read_handle(ext4_vfs_ctx_t *ctx, ext4_file_handle_t *handle, void *buf,
                         uint64_t offset, uint32_t length, uint32_t *out_read) {
    if (!ctx || !handle || !out_read) return -EINVAL;
    *out_read = 0;
    if (length == 0) return 0;
    if (!buf) return -EINVAL;

    if (!ctx->overlay && ctx->enable_direct_io && ctx->lower_read_only &&
        ctx->extent_cache && !handle->is_dir) {
        ext4_extent_map_t *map = (ext4_extent_map_t *)ReadPointerAcquire(
            (PVOID volatile *)&handle->cached_extents);
        int rc = 0;
        if (!map) {
            map = ext4_extent_cache_get(ctx->extent_cache, handle->ino);
            if (!map) {
                ztrace_lock_guard_t lg = ztrace_srw_acquire_shared(
                    &ctx->rwlock, "ctx->rwlock wait (S)", "ctx->rwlock hold (S)");
                EnterCriticalSection(&ctx->fs_lock);
                rc = ext4_extent_extract(ctx->fs, handle->ino, &map);
                LeaveCriticalSection(&ctx->fs_lock);
                ztrace_srw_release_shared(&ctx->rwlock, &lg);
                if (rc == 0 && map) {
                    ext4_extent_cache_put(ctx->extent_cache, map);
                }
            }
            if (rc == 0 && map) {
                ext4_extent_map_t *prev = (ext4_extent_map_t *)InterlockedCompareExchangePointer(
                    (PVOID volatile *)&handle->cached_extents, map, NULL);
                if (prev != NULL) {
                    ext4_extent_map_release(map);
                    map = prev;
                }
            } else if (map) {
                ext4_extent_map_release(map);
                map = NULL;
            }
        }
        if (rc == 0 && map) {
            return ext4_extent_pread(ctx->fs->io, map, buf, offset, length, out_read);
        }
        if (rc == -EISDIR) {
            return rc;
        }
    }

    return ext4_vfs_read(ctx, handle->ino, buf, offset, length, out_read);
}

int ext4_vfs_get_extents(ext4_vfs_ctx_t *ctx, const char *path, ext4_extent_map_t **out_map) {
    char norm[1024];
    ext2_ino_t ino = 0;
    int rc;

    if (!ctx || !path || !out_map) return -EINVAL;
    *out_map = NULL;

    rc = ext4_vfs_normalize_path(path, norm, sizeof(norm));
    if (rc != 0) return rc;

    {
        ztrace_lock_guard_t lg = ztrace_srw_acquire_shared(
            &ctx->rwlock, "ctx->rwlock wait (S)", "ctx->rwlock hold (S)");
        EnterCriticalSection(&ctx->fs_lock);
        rc = ext4_vfs_lookup_locked(ctx, norm, &ino);
        if (rc == 0) {
            rc = ext4_extent_extract(ctx->fs, ino, out_map);
        }
        LeaveCriticalSection(&ctx->fs_lock);
        ztrace_srw_release_shared(&ctx->rwlock, &lg);
    }
    return rc;
}
