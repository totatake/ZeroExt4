#ifndef ZEROEXT4_EXTENT_WALK_H
#define ZEROEXT4_EXTENT_WALK_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <ext2fs/ext2fs.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Largest number of blocks handled by a single io_channel_read_blk64()/write_blk64() call. */
#define EXTENT_MAX_IO_BLKS 1024U

/* Terminal "no more extents" classification shared by every extent-tree walker. */
int ext4_extent_is_end_err(errcode_t retval);

/* Next leaf after the handle's current leaf in multi-level extent trees (eh_depth >= 1).
 * Returns 0 and fills *out_next on success, EXT2_ET_EXTENT_NO_NEXT at the last leaf. */
errcode_t ext4_extent_find_next_leaf_after(ext2_extent_handle_t ehandle,
                                           struct ext2fs_extent *out_next);

/* Single guard deciding whether the batched extent I/O fast paths may handle an inode.
 * Read and write paths must use the same predicate to stay symmetric. */
int ext4_extent_fast_io_supported(ext2_filsys fs, const struct ext2_inode *inode);

/* Selects a block scratch buffer: reuses stack_buf when stack_sz is enough, otherwise
 * allocates *out_heap. Returns 0 on success, EXT2_ET_NO_MEMORY on allocation failure. */
errcode_t ext4_extent_block_buf(uint32_t blocksize, uint8_t *stack_buf, size_t stack_sz,
                                uint8_t **out_heap, uint8_t **out_buf);

/* Read byte_len bytes starting at in_blk of pblk into dst through the block cache layer. */
errcode_t ext4_extent_read_data_blocks(io_channel io, uint32_t blocksize, blk64_t pblk,
                                       uint8_t *dst, uint32_t in_blk, uint32_t byte_len,
                                       uint8_t *blk_buf);

/* Write byte_len bytes from src starting at in_blk of pblk. Partial blocks are read-modify-
 * written (zero-filled when already_initialized == 0); full blocks are batched. */
errcode_t ext4_extent_write_data_blocks(ext2_filsys fs, blk64_t pblk, const uint8_t *src,
                                        uint32_t in_blk, uint32_t byte_len,
                                        int already_initialized, uint8_t *blk_buf);

#ifdef __cplusplus
}
#endif

#endif /* ZEROEXT4_EXTENT_WALK_H */
