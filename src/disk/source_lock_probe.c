#include "source_lock_probe.h"
#include "../common/ext4_errno.h"

#include <string.h>

/* Non-destructive exclusivity probe: a single GENERIC_READ open with no share mode.
 * No write flags, no create/disposition, and it does not go through win32_io, so the
 * partition range clamp of the I/O engine is untouched. */
int ext4_probe_source_lock(const char *path_utf8, source_lock_probe_t *out) {
    wchar_t wpath[1024];
    DWORD attrs;
    DWORD flags = FILE_FLAG_SEQUENTIAL_SCAN;
    HANDLE h;

    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    if (!path_utf8 || path_utf8[0] == '\0') {
        out->state = SOURCE_LOCK_UNKNOWN;
        return -1;
    }
    strncpy_s(out->path, sizeof(out->path), path_utf8, _TRUNCATE);

    if (ext4_utf8_to_wide(path_utf8, wpath, sizeof(wpath) / sizeof(wpath[0])) != 0) {
        out->state = SOURCE_LOCK_UNKNOWN;
        return -1;
    }

    attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        out->win32_error = (uint32_t)GetLastError();
        out->state = (out->win32_error == ERROR_ACCESS_DENIED) ? SOURCE_LOCK_DENIED : SOURCE_LOCK_UNKNOWN;
        return 0;
    }
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
        /* Directories are not mount sources; exclusivity is not meaningful here. */
        out->state = SOURCE_LOCK_UNKNOWN;
        return 0;
    }
    if (_strnicmp(path_utf8, "\\\\.\\", 4) == 0) {
        flags = 0; /* device paths reject FILE_FLAG_SEQUENTIAL_SCAN */
    }

    h = CreateFileW(wpath, GENERIC_READ, 0, NULL, OPEN_EXISTING, flags, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        out->state = SOURCE_LOCK_FREE;
        out->win32_error = 0;
        return 0;
    }

    out->win32_error = (uint32_t)GetLastError();
    switch (out->win32_error) {
        case ERROR_SHARING_VIOLATION:
            out->state = SOURCE_LOCK_BUSY;
            break;
        case ERROR_ACCESS_DENIED:
            out->state = SOURCE_LOCK_DENIED;
            break;
        default:
            out->state = SOURCE_LOCK_UNKNOWN;
            break;
    }
    return 0;
}

const char *ext4_source_lock_state_name(source_lock_state_t state) {
    switch (state) {
        case SOURCE_LOCK_FREE:    return "free";
        case SOURCE_LOCK_BUSY:    return "busy";
        case SOURCE_LOCK_DENIED:  return "denied";
        case SOURCE_LOCK_UNKNOWN: return "unknown";
        default:                  return "unknown";
    }
}
