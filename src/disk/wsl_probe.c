#include "wsl_probe.h"
#include "../common/ext4_errno.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define WSL_PROBE_TIMEOUT_MS  3000
#define WSL_PROBE_READ_CHUNK  4096U
#define WSL_PROBE_MAX_RAW     (256U * 1024U)

static int wsl_name_is_header(const char *line) {
    return _stricmp(line, "Distro") == 0 ||
           _stricmp(line, "Default Distro") == 0 ||
           _stricmp(line, "Running") == 0;
}

static void wsl_record_name(wsl_probe_t *out, const char *name) {
    if (out->running_count < 0) out->running_count = 0;
    if (out->running_count < WSL_PROBE_MAX_NAMES) {
        strncpy_s(out->running_names[out->running_count],
                  WSL_PROBE_NAME_CHARS, name, _TRUNCATE);
    } else {
        out->truncated = 1;
    }
    out->running_count++;
}

/* wsl.exe emits UTF-16LE (with BOM) on most hosts and UTF-8 on newer builds. */
static int wsl_decode_output(const uint8_t *buf, size_t len, char *out, size_t out_bytes) {
    if (len >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        size_t wchars = (len - 2) / 2;
        wchar_t *wide;
        int rc;
        if (wchars == 0) {
            out[0] = '\0';
            return 0;
        }
        wide = (wchar_t *)malloc((wchars + 1) * sizeof(wchar_t));
        if (!wide) return -1;
        memcpy(wide, buf + 2, wchars * sizeof(wchar_t));
        wide[wchars] = L'\0';
        rc = ext4_wide_to_utf8(wide, out, out_bytes);
        free(wide);
        return rc;
    }
    if (len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
        buf += 3;
        len -= 3;
    }
    if (len >= out_bytes) len = out_bytes - 1;
    memcpy(out, buf, len);
    out[len] = '\0';
    return 0;
}

void ext4_parse_wsl_running_output(wsl_probe_t *out, const char *text) {
    const char *p = text;
    if (!out) return;
    out->running_count = 0;
    if (!text) return;

    while (*p) {
        char line[256];
        size_t i = 0;
        int has_invalid_token = 0;

        while (*p != '\0' && *p != '\n') {
            if (i + 1 < sizeof(line)) line[i++] = *p;
            p++;
        }
        line[i] = '\0';
        if (*p == '\n') p++;

        while (i > 0 && (line[i - 1] == '\r' || line[i - 1] == ' ' || line[i - 1] == '\t')) {
            line[--i] = '\0';
        }
        if (i == 0) continue;

        /* Trim leading whitespace, optional '*' marker, then whitespace again. */
        while (i > 0 && (line[0] == ' ' || line[0] == '\t')) {
            memmove(line, line + 1, i);
            i--;
        }
        if (i > 0 && line[0] == '*') {
            memmove(line, line + 1, i);
            i--;
        }
        while (i > 0 && (line[0] == ' ' || line[0] == '\t')) {
            memmove(line, line + 1, i);
            i--;
        }
        if (i == 0) continue;

        /* Strip optional trailing " (Default)" marker. */
        if (i > 10 && strcmp(line + i - 10, " (Default)") == 0) {
            i -= 10;
            line[i] = '\0';
            while (i > 0 && (line[i - 1] == ' ' || line[i - 1] == '\t')) {
                line[--i] = '\0';
            }
        }
        if (i == 0 || wsl_name_is_header(line)) continue;

        /* Valid WSL distro names contain no whitespace, ':' or '/'. Prose/errors do. */
        for (size_t j = 0; j < i; j++) {
            unsigned char ch = (unsigned char)line[j];
            if (ch == ' ' || ch == '\t' || ch == ':' || ch == '/' || ch < 0x20U) {
                has_invalid_token = 1;
                break;
            }
        }
        if (has_invalid_token) continue;

        wsl_record_name(out, line);
    }
}

static void wsl_drain_pipe_bounded(HANDLE rd, uint8_t **raw, size_t *raw_len,
                                   size_t *raw_cap, int *truncated) {
    for (;;) {
        DWORD avail = 0, got = 0, to_read;
        if (!PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) || avail == 0) break;
        to_read = (avail > WSL_PROBE_READ_CHUNK) ? (DWORD)WSL_PROBE_READ_CHUNK : avail;

        if (*raw_len >= WSL_PROBE_MAX_RAW) {
            uint8_t discard[WSL_PROBE_READ_CHUNK];
            if (!ReadFile(rd, discard, to_read, &got, NULL) || got == 0) break;
            *truncated = 1;
            continue;
        }
        if (*raw_len + to_read > *raw_cap) {
            size_t new_cap = (*raw_cap) * 2;
            uint8_t *nb;
            if (new_cap < *raw_len + to_read) new_cap = *raw_len + to_read;
            if (new_cap > WSL_PROBE_MAX_RAW) new_cap = WSL_PROBE_MAX_RAW;
            if (new_cap > *raw_cap) {
                nb = (uint8_t *)realloc(*raw, new_cap);
                if (!nb) break;
                *raw = nb;
                *raw_cap = new_cap;
            }
        }
        if (*raw_len + to_read > *raw_cap) {
            to_read = (DWORD)(*raw_cap - *raw_len);
        }
        if (to_read == 0 || !ReadFile(rd, *raw + *raw_len, to_read, &got, NULL) || got == 0) {
            break;
        }
        *raw_len += got;
    }
}

int ext4_probe_wsl_running(wsl_probe_t *out) {
    wchar_t exe[MAX_PATH];
    WCHAR sysdir[MAX_PATH];
    SECURITY_ATTRIBUTES sa;
    HANDLE rd = NULL, wr = NULL;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    uint8_t *raw;
    size_t raw_cap = 64U * 1024U, raw_len = 0;
    DWORD exit_code = 1;
    int rc = -1;

    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->running_count = -1;

    raw = (uint8_t *)malloc(raw_cap);
    if (!raw) {
        snprintf(out->last_error, sizeof(out->last_error), "out_of_memory");
        return -1;
    }

    exe[0] = L'\0';
    if (GetSystemDirectoryW(sysdir, MAX_PATH) > 0) {
        _snwprintf_s(exe, _countof(exe), _TRUNCATE, L"%ls\\wsl.exe", sysdir);
        if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) exe[0] = L'\0';
    }
    if (exe[0] == L'\0' && SearchPathW(NULL, L"wsl.exe", NULL, MAX_PATH, exe, NULL) == 0) {
        snprintf(out->last_error, sizeof(out->last_error), "wsl.exe not found");
        free(raw);
        return -1;
    }

    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    if (!CreatePipe(&rd, &wr, &sa, 0)) {
        snprintf(out->last_error, sizeof(out->last_error), "CreatePipe failed (%lu)", (unsigned long)GetLastError());
        free(raw);
        return -1;
    }
    if (!SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(rd);
        CloseHandle(wr);
        free(raw);
        snprintf(out->last_error, sizeof(out->last_error), "SetHandleInformation failed");
        return -1;
    }

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.wShowWindow = SW_HIDE;
    memset(&pi, 0, sizeof(pi));

    {
        size_t full_cmd_cch = MAX_PATH + 40;
        wchar_t *full_cmd = (wchar_t *)malloc(full_cmd_cch * sizeof(wchar_t));
        if (!full_cmd) {
            snprintf(out->last_error, sizeof(out->last_error), "out_of_memory");
            CloseHandle(rd);
            CloseHandle(wr);
            free(raw);
            return -1;
        }
        _snwprintf_s(full_cmd, full_cmd_cch, _TRUNCATE, L"\"%ls\" --list --running --quiet", exe);
        if (!CreateProcessW(exe, full_cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            snprintf(out->last_error, sizeof(out->last_error), "CreateProcessW failed (%lu)", (unsigned long)GetLastError());
            CloseHandle(rd);
            CloseHandle(wr);
            free(full_cmd);
            free(raw);
            return -1;
        }
        free(full_cmd);
    }
    CloseHandle(wr);
    wr = NULL;

    {
        DWORD waited = 0;
        int finished = 0;
        while (waited < WSL_PROBE_TIMEOUT_MS) {
            DWORD avail = 0;
            if (PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) && avail > 0) {
                wsl_drain_pipe_bounded(rd, &raw, &raw_len, &raw_cap, &out->truncated);
                continue;
            }
            if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
                finished = 1;
                break;
            }
            waited += 50;
        }
        if (!finished) {
            if (WaitForSingleObject(pi.hProcess, WSL_PROBE_TIMEOUT_MS - waited) == WAIT_OBJECT_0) {
                finished = 1;
            }
        }
        if (!finished) {
            out->timed_out = 1;
            out->available = 0;
            out->running_count = -1;
            snprintf(out->last_error, sizeof(out->last_error), "timeout");
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 500);
        }
    }

    exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    /* Drain whatever is still buffered after exit. */
    if (!out->timed_out) {
        wsl_drain_pipe_bounded(rd, &raw, &raw_len, &raw_cap, &out->truncated);
    }
    CloseHandle(rd);

    if (!out->timed_out) {
        size_t text_cap = raw_len * 4 + 64;
        char *text = (char *)malloc(text_cap);
        out->available = (exit_code == 0) ? 1 : 0;
        if (!text) {
            out->available = 0;
            out->running_count = -1;
            snprintf(out->last_error, sizeof(out->last_error), "out_of_memory");
        } else if (!out->available) {
            out->running_count = -1;
            snprintf(out->last_error, sizeof(out->last_error), "wsl.exe exit %lu", (unsigned long)exit_code);
        } else if (raw_len == 0) {
            out->running_count = 0;
        } else if (wsl_decode_output(raw, raw_len, text, text_cap) == 0) {
            ext4_parse_wsl_running_output(out, text);
        } else {
            out->running_count = -1;
            snprintf(out->last_error, sizeof(out->last_error), "decode failed");
        }
        free(text);
        rc = 0;
    }

    free(raw);
    return rc;
}
