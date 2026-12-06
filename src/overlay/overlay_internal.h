#ifndef ZEROEXT4_OVERLAY_INTERNAL_H
#define ZEROEXT4_OVERLAY_INTERNAL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stddef.h>
#include <stdint.h>

#define OV_WHITEOUT_PREFIX  ".wh."
#define OV_OPAQUE_NAME      ".wh.__dir_opaque"
#define OV_OPAQUE_NAME_W    L".wh.__dir_opaque"
#define OV_LOWER_ID_NAME    ".wh.__ext4_lower_id"
#define OV_LOWER_ID_NAME_W  L".wh.__ext4_lower_id"
#define OV_MAX_WALK_DEPTH   128

int overlay_win32_err_to_errno(DWORD err);
int overlay_normalize_upper_dir_w(const char *upper_dir_utf8, wchar_t *out_full_w,
                                  size_t out_cch, int *out_is_file);
void overlay_join_child_norm(const char *parent_norm, const char *name,
                             char *out, size_t out_sz);
int overlay_delete_tree_w(const wchar_t *path_w, uint64_t *io_removed);

#endif /* ZEROEXT4_OVERLAY_INTERNAL_H */
