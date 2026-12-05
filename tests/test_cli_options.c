#include "test_common.h"
#include "zeroext4_version.h"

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
 * Option-scheme CLI contract:
 *   [--ro-fast | --ro-std | --rw-std | --rw-fast | --overlay-fast <dir> | --overlay-std <dir>]
 * Every case uses a non-existent --source so no WinFsp mount point is ever created:
 * conflicts and removed flags must fail at stage "args", accepted flags must fail at stage "vfs_mount".
 */
static int test_cli_option_conflicts(void) {
    static const char *const conflict_cases[] = {
        "--ro-fast --ro-std",
        "--ro-fast --rw-std",
        "--ro-std --overlay-fast C:\\dummy_upper",
        "--rw-std --rw-fast",
        "--overlay-fast C:\\dummy_upper --overlay-std C:\\dummy_upper",
        "--rw-fast --overlay-std C:\\dummy_upper"
    };
    char args[2048];
    char out[4096];
    int rc;

    for (size_t i = 0; i < sizeof(conflict_cases) / sizeof(conflict_cases[0]); i++) {
        snprintf(args, sizeof(args),
                 "mount --source \"%s\" --mountpoint Z: %s --json-events",
                 g_cli_missing_src, conflict_cases[i]);
        rc = run_cli(out, sizeof(out), args);
        TEST_ASSERT_EQ_INT(1, rc);
        TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
        TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
        TEST_ASSERT(strstr(out, "are mutually exclusive") != NULL);
    }

    /* Missing upperdir path for --overlay-fast / --overlay-std */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --json-events --overlay-fast",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);

    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --json-events --overlay-std",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);

    /* --ignore-csum-errors is not allowed in RW modes */
    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --rw-std --ignore-csum-errors --json-events",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
    TEST_ASSERT(strstr(out, "--ignore-csum-errors is only supported") != NULL);

    snprintf(args, sizeof(args),
             "mount --source \"%s\" --mountpoint Z: --rw-fast --ignore-csum-errors --json-events",
             g_cli_missing_src);
    rc = run_cli(out, sizeof(out), args);
    TEST_ASSERT_EQ_INT(1, rc);
    TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
    TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);

    return 0;
}

static int test_cli_removed_legacy_options(void) {
    static const struct {
        const char *cli_flag;
        const char *expected_substr;
    } legacy_cases[] = {
        { "--no-direct-io",  "--no-direct-io was removed; use --ro-std" },
        { "--direct-io",     "--direct-io was removed; use --ro-fast" },
        { "--no-ro-fast-io", "--no-ro-fast-io was removed; use --ro-std" },
        { "--ro-fast-io",    "--ro-fast-io was removed; use --ro-fast" },
        { "--rw-fast-io",    "--rw-fast-io was removed; use --rw-fast instead." },
        { "--ro",            "--ro was removed; use --ro-fast (default) or --ro-std instead." },
        { "--rw",            "--rw was removed; use --rw-std or --rw-fast instead." },
        { "--overlay C:\\dummy_upper", "--overlay was removed from mount; use --overlay-fast" }
    };
    static const char *const valid_cases[] = {
        "",
        "--ro-fast",
        "--ro-std",
        "--rw-std",
        "--rw-fast",
        "--overlay-fast C:\\dummy_upper",
        "--overlay-std C:\\dummy_upper"
    };
    char args[2048];
    char out[4096];
    int rc;

    for (size_t i = 0; i < sizeof(legacy_cases) / sizeof(legacy_cases[0]); i++) {
        snprintf(args, sizeof(args),
                 "mount --source \"%s\" --mountpoint Z: %s --json-events",
                 g_cli_missing_src, legacy_cases[i].cli_flag);
        rc = run_cli(out, sizeof(out), args);
        TEST_ASSERT_EQ_INT(1, rc);
        TEST_ASSERT(strstr(out, "\"stage\":\"args\"") != NULL);
        TEST_ASSERT(strstr(out, "\"code\":-22") != NULL);
        TEST_ASSERT(strstr(out, legacy_cases[i].expected_substr) != NULL);
    }

    for (size_t i = 0; i < sizeof(valid_cases) / sizeof(valid_cases[0]); i++) {
        snprintf(args, sizeof(args),
                 "mount --source \"%s\" --mountpoint Z: %s --json-events",
                 g_cli_missing_src, valid_cases[i]);
        rc = run_cli(out, sizeof(out), args);
        TEST_ASSERT_EQ_INT(1, rc);
        TEST_ASSERT(strstr(out, "\"stage\":\"args\"") == NULL);
        TEST_ASSERT(strstr(out, "\"stage\":\"vfs_mount\"") != NULL);
    }

    return 0;
}

static int test_cli_version_command(void) {
    char out[4096];
    int rc;

    rc = run_cli(out, sizeof(out), "version --json");
    TEST_ASSERT_EQ_INT(0, rc);
    TEST_ASSERT(strstr(out, "\"version\":\"" ZEROEXT4_VERSION_STRING "\"") != NULL);
    TEST_ASSERT(strstr(out, "\"libext2fs_version\":") != NULL);

    rc = run_cli(out, sizeof(out), "--version");
    TEST_ASSERT_EQ_INT(0, rc);
    TEST_ASSERT(strstr(out, "ZeroExt4 " ZEROEXT4_VERSION_STRING) != NULL);

    return 0;
}

int run_suite_cli_options(void) {
    int suite_failures = 0;
    printf("\n=== Suite: cli_options ===\n");
    test_make_temp_path(g_cli_missing_src, sizeof(g_cli_missing_src), "cli_opts_missing.img");
    DeleteFileA(g_cli_missing_src);
    RUN_TEST(test_cli_option_conflicts);
    RUN_TEST(test_cli_removed_legacy_options);
    RUN_TEST(test_cli_version_command);
    return suite_failures;
}
