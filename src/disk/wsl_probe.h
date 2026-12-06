#ifndef ZEROEXT4_WSL_PROBE_H
#define ZEROEXT4_WSL_PROBE_H

#ifdef __cplusplus
extern "C" {
#endif

#define WSL_PROBE_MAX_NAMES 8
#define WSL_PROBE_NAME_CHARS 64

typedef struct wsl_probe {
    int  available;                              /* wsl.exe ran and exited with 0 */
    int  running_count;                          /* distros reported by --list --running (-1 when unknown) */
    char running_names[WSL_PROBE_MAX_NAMES][WSL_PROBE_NAME_CHARS];
    int  truncated;                              /* more names than the captured window */
    int  timed_out;
    char last_error[128];
} wsl_probe_t;

/* Parses decoded text from `wsl.exe --list --running [--quiet]` into out. */
void ext4_parse_wsl_running_output(wsl_probe_t *out, const char *text);

/* Runs `wsl.exe --list --running --quiet` with a hard timeout. Never blocks the caller beyond
 * WSL_PROBE_TIMEOUT_MS and never fails the surrounding diagnostic flow. */
int ext4_probe_wsl_running(wsl_probe_t *out);

#ifdef __cplusplus
}
#endif

#endif /* ZEROEXT4_WSL_PROBE_H */
