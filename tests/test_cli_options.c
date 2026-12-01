#include "test_common.h"

#ifndef ZEROEXT4_CLI_PATH
#define ZEROEXT4_CLI_PATH "zeroext4.exe"
#endif

static char g_cli_missing_src[MAX_PATH];

/* Runs zeroext4.exe with merged stdout/stderr capture. */
static int run_cli(char *out, size_t out_sz, const char *args) {
    wchar_t wcmd[4096];
    char cmd[4096];
    SECURITY_ATTRIBUTES sa;
    HANDLE h_read = NULL, h_write = NULL;
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    DWORD code = (DWORD)-1;
    DWORD total = 0, got = 0;
    static char capture[16384];

    snprintf(cmd, sizeof(cmd), "\"%s\" %s", ZEROEXT4_CLI_PATH, args);
    if (MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wcmd, (int)_countof(wcmd)) <= 0) return -1;

    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    if (!CreatePipe(&h_read, &h_write, &sa, 0)) return -1;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = h_write;
    si.hStdError = h_write;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    if (!CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(h_read);
        fprintf(stderr, "  ERROR: cannot launch '%s' (err=%lu)\n", cmd, (unsigned long)GetLastError());
        return -1;
    }
    CloseHandle(h_write);

    while (total < sizeof(capture)) {
        char chunk[2048];
        DWORD n = 0;
        DWORD space = (DWORD)(sizeof(capture) - total);
        DWORD want = (space < (DWORD)sizeof(chunk)) ? space : (DWORD)sizeof(chunk);
        if (!ReadFile(h_read, chunk, want, &n, NULL) || n == 0) break;
        memcpy(capture + total, chunk, n);
        total += n;
    }
    CloseHandle(h_read);

    WaitForSingleObject(pi.hProcess, 30000);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (out && out_sz > 0) {
        got = (total < out_sz - 1) ? total : (DWORD)(out_sz - 1);
        memcpy(out, capture, got);
        out[got] = '\0';
    }
    return (int)code;
}

/*
 * Option-scheme CLI contract (see docs/reports/direct-io-rw-fast-io-integration-study.md):
 *   --ro / --rw / --ro-fast-io / --no-ro-fast-io / --rw-fast-io
 * Every case uses a non-existent --source so no WinFsp mount point is ever created:
 * conflicts must fail at stage "args", accepted flags must fail at stage "vfs_mount".
 */
static int test_cli_option_conflicts(void) {
    char args[2048];
    char out[4096];
    int rc;

    /* 1. --ro and --rw are mutually exclusive */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --ro --rw --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--ro and --rw cannot be used together") != NULL);

    /* 2. --ro-fast-io and --no-ro-fast-io are mutually exclusive */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --ro-fast-io --no-ro-fast-io --json-events",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--ro-fast-io and --no-ro-fast-io cannot be used together") != NULL);

    /* 3. --ro-fast-io requires Read-Only / --overlay mode */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --rw --ro-fast-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--ro-fast-io is only supported in Read-Only") != NULL);

    /* 4. --no-ro-fast-io is not applicable to Read-Write mode */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --rw --no-ro-fast-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--no-ro-fast-io is only supported in Read-Only") != NULL);

    /* 5. --rw-fast-io still requires --rw */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --rw-fast-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--rw-fast-io is only supported with --rw") != NULL);

    /* 6. --ro and --overlay are mutually exclusive */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --ro --overlay C:\\dummy_upper --json-events",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--ro and --overlay cannot be used together") != NULL);

    return 0;
}

static int test_cli_deprecated_aliases(void) {
    char args[2048];
    char out[4096];
    int rc;

    /* 1. Legacy --no-direct-io is still accepted (same path as --no-ro-fast-io) and warns. */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --no-direct-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "--no-direct-io is deprecated") != NULL);
    TEST_ASSERT(strstr(out, "--no-ro-fast-io instead") != NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") == NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"vfs_mount\"") != NULL);

    /* 2. Legacy --direct-io is still accepted (same path as --ro-fast-io) and warns. */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --direct-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "--direct-io is deprecated") != NULL);
    TEST_ASSERT(strstr(out, "--ro-fast-io instead") != NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") == NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"vfs_mount\"") != NULL);

    /* 3. New spelling must not warn. */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --ro --ro-fast-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "deprecated") == NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"vfs_mount\"") != NULL);

    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --no-ro-fast-io --json-events", g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "deprecated") == NULL);
    TEST_ASSERT(strstr(out, "\"stage\":\"vfs_mount\"") != NULL);

    /* 4. A legacy alias still conflicts with the new spelling of its opposite. */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --ro-fast-io --no-direct-io --json-events",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "--ro-fast-io and --no-ro-fast-io cannot be used together") != NULL);

    return 0;
}

int run_suite_cli_options(void) {
    int suite_failures = 0;
    printf("\n=== Suite: cli_options ===\n");
    test_make_temp_path(g_cli_missing_src, sizeof(g_cli_missing_src), "cli_opts_missing.img");
    DeleteFileA(g_cli_missing_src);
    RUN_TEST(test_cli_option_conflicts);
    RUN_TEST(test_cli_deprecated_aliases);
    return suite_failures;
}
