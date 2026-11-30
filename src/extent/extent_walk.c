#include "extent_walk.h"
#include <stdlib.h>
#include <string.h>

int ext4_extent_is_end_err(errcode_t retval) {
    if (retval == EXT2_ET_EXTENT_NOT_FOUND) return 1;
#ifdef EXT2_ET_EXTENT_NO_NEXT
    if (retval == EXT2_ET_EXTENT_NO_NEXT) return 1;
#endif
    return 0;
}

errcode_t ext4_extent_find_next_leaf_after(ext2_extent_handle_t ehandle,
                                           struct ext2fs_extent *out_next) {
    struct ext2fs_extent ext;
    errcode_t rc = ext2fs_extent_get(ehandle, EXT2_EXTENT_NEXT_SIB, &ext);
    if (rc == 0) {
        *out_next = ext;
        return 0;
    }
    if (rc != EXT2_ET_EXTENT_NO_NEXT) {
        return rc;
    }
    for (;;) {
        rc = ext2fs_extent_get(ehandle, EXT2_EXTENT_UP, &ext);
        if (rc == EXT2_ET_EXTENT_NO_UP) {
            return EXT2_ET_EXTENT_NO_NEXT;
        }
        if (rc != 0) {
            return rc;
        }
        rc = ext2fs_extent_get(ehandle, EXT2_EXTENT_NEXT_SIB, &ext);
        if (rc == 0) {
            while (!(ext.e_flags & EXT2_EXTENT_FLAGS_LEAF)) {
                rc = ext2fs_extent_get(ehandle, EXT2_EXTENT_DOWN, &ext);
                if (rc != 0) return rc;
            }
            *out_next = ext;
            return 0;
        }
        if (rc != EXT2_ET_EXTENT_NO_NEXT) {
            return rc;
        }
    }
}

int ext4_extent_fast_io_supported(ext2_filsys fs, const struct ext2_inode *inode) {
    if (!fs || !inode) return 0;
    if (!LINUX_S_ISREG(inode->i_mode)) return 0;
    if (!(inode->i_flags & EXT4_EXTENTS_FL)) return 0;
    if (inode->i_flags & EXT4_INLINE_DATA_FL) return 0;
    if (ext2fs_has_feature_bigalloc(fs->super)) return 0;
    if (fs->flags & EXT2_FLAG_SHARE_DUP) return 0;
    return 1;
}

errcode_t ext4_extent_block_buf(uint32_t blocksize, uint8_t *stack_buf, size_t stack_sz,
                                uint8_t **out_heap, uint8_t **out_buf) {
    *out_heap = NULL;
    if (blocksize <= stack_sz) {
        *out_buf = stack_buf;
        return 0;
    }
    *out_heap = (uint8_t *)malloc(blocksize);
    if (!*out_heap) {
        *out_buf = NULL;
        return EXT2_ET_NO_MEMORY;
    }
    *out_buf = *out_heap;
    return 0;
}

errcode_t ext4_extent_read_data_blocks(io_channel io, uint32_t blocksize, blk64_t pblk,
                                       uint8_t *dst, uint32_t in_blk, uint32_t byte_len,
                                       uint8_t *blk_buf) {
    /* blocksize is authoritative: callers pass the block size that pblk is expressed in,
     * and io->block_size is kept equal to it by ext2fs_open2()/win32_set_blksize(). */
    uint32_t bsz = blocksize;
    uint32_t rem = byte_len;
    blk64_t cur_pblk = pblk;
    errcode_t retval = 0;

    if (rem == 0 || bsz == 0) return 0;

    if (in_blk != 0 || rem < bsz) {
        uint32_t c = bsz - in_blk;
        if (c > rem) c = rem;
        retval = io_channel_read_blk64(io, cur_pblk, 1, blk_buf);
        if (retval != 0) return retval;
        memcpy(dst, blk_buf + in_blk, c);
        dst += c;
        rem -= c;
        cur_pblk++;
    }

    while (rem >= bsz) {
        uint32_t full_blks = rem / bsz;
        uint32_t batch = (full_blks > EXTENT_MAX_IO_BLKS) ? EXTENT_MAX_IO_BLKS : full_blks;
        retval = io_channel_read_blk64(io, cur_pblk, (int)batch, dst);
        if (retval != 0) return retval;
        dst += (size_t)batch * bsz;
        rem -= batch * bsz;
        cur_pblk += batch;
    }

    if (rem > 0) {
        retval = io_channel_read_blk64(io, cur_pblk, 1, blk_buf);
        if (retval != 0) return retval;
        memcpy(dst, blk_buf, rem);
    }

    return 0;
}

errcode_t ext4_extent_write_data_blocks(ext2_filsys fs, blk64_t pblk, const uint8_t *src,
                                        uint32_t in_blk, uint32_t byte_len,
                                        int already_initialized, uint8_t *blk_buf) {
    uint32_t bsz = (uint32_t)fs->blocksize;
    uint32_t rem = byte_len;
    blk64_t cur_pblk = pblk;
    errcode_t retval = 0;

    if (rem == 0) return 0;

    if (in_blk != 0 || rem < bsz) {
        uint32_t c = bsz - in_blk;
        if (c > rem) c = rem;
        if (already_initialized) {
            retval = io_channel_read_blk64(fs->io, cur_pblk, 1, blk_buf);
            if (retval != 0) return retval;
        } else {
            memset(blk_buf, 0, bsz);
        }
        memcpy(blk_buf + in_blk, src, c);
        retval = io_channel_write_blk64(fs->io, cur_pblk, 1, blk_buf);
        if (retval != 0) return retval;
        src += c;
        rem -= c;
        cur_pblk++;
    }

    while (rem >= bsz) {
        uint32_t full_blks = rem / bsz;
        uint32_t batch = (full_blks > EXTENT_MAX_IO_BLKS) ? EXTENT_MAX_IO_BLKS : full_blks;
        retval = io_channel_write_blk64(fs->io, cur_pblk, (int)batch, src);
        if (retval != 0) return retval;
        src += (size_t)batch * bsz;
        rem -= batch * bsz;
        cur_pblk += batch;
    }

    if (rem > 0) {
        if (already_initialized) {
            retval = io_channel_read_blk64(fs->io, cur_pblk, 1, blk_buf);
            if (retval != 0) return retval;
        } else {
            memset(blk_buf, 0, bsz);
        }
        memcpy(blk_buf, src, rem);
        retval = io_channel_write_blk64(fs->io, cur_pblk, 1, blk_buf);
        if (retval != 0) return retval;
    }

    return 0;
}
