#ifndef ZEROEXT4_SOURCE_LOCK_PROBE_H
#define ZEROEXT4_SOURCE_LOCK_PROBE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum source_lock_state {
    SOURCE_LOCK_FREE = 0,     /* exclusive open succeeded: no other process holds it exclusively */
    SOURCE_LOCK_BUSY = 1,     /* ERROR_SHARING_VIOLATION: another process has it open exclusively */
    SOURCE_LOCK_DENIED = 2,   /* ERROR_ACCESS_DENIED: insufficient privileges, state undetermined */
    SOURCE_LOCK_UNKNOWN = 3   /* undetermined (missing path, resource failure) */
} source_lock_state_t;

typedef struct source_lock_probe {
    source_lock_state_t state;
    uint32_t            win32_error;   /* raw GetLastError() value, 0 when free */
    char                path[512];     /* probed path as given (UTF-8) */
} source_lock_probe_t;

/* Read-only, share-mode-free test open. Never writes and never creates. */
int ext4_probe_source_lock(const char *path_utf8, source_lock_probe_t *out);

const char *ext4_source_lock_state_name(source_lock_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* ZEROEXT4_SOURCE_LOCK_PROBE_H */
