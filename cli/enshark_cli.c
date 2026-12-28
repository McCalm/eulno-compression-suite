/* ==============================================================================
 * FILE:         cli/enshark_cli.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Native C99 Win32 Console-Buffer TUI Host for Official Shark Engine
 * VERSION:      v2.0.0-beta
 * DATE:         2026-12-21 21:38
 *
 * DESCRIPTION:  Lightweight Win32 TUI host that updates live Memory Pool,
 *               Current File, Timestamp, and bottom status row scroll-immune via
 *               Win32 WriteConsoleOutputCharacterA over named shared memory.
 * ============================================================================== */

#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma pack(push, 1)
typedef struct {
    volatile uint32_t active;      /* 0=idle, 1=live_tui, 2=finished */
    volatile uint32_t seq;         /* atomic frame counter */
    char              pool_row[96];/* Live Memory Pool row */
    char              plan_row[96];/* Live Current File row */
    char              time_row[96];/* Live Timestamp row */
    char              stat_row[96];/* Single bottom status row (s_stat_y) */
} SharkShmTelemetry;
#pragma pack(pop)

static void write_buf_row(HANDLE hOut, SHORT y, SHORT w, const char *text) {
    if (y < 0 || text[0] == '\0') return;
    char row[244];
    memset(row, ' ', (size_t)w);
    size_t sl = strlen(text);
    if (sl > (size_t)w) sl = (size_t)w;
    memcpy(row, text, sl);
    COORD pos = { 0, y };
    DWORD wr = 0;
    WriteConsoleOutputCharacterA(hOut, row, (DWORD)w, pos, &wr);
}

static void render_shm_lines(const SharkShmTelemetry *shm, bool final_flush) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (hOut == INVALID_HANDLE_VALUE || !GetConsoleMode(hOut, &mode)) return;

    static SHORT s_stat_y = -1;
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(hOut, &csbi)) return;

    if (shm->stat_row[0] == '\0') return;
    if (s_stat_y < 0) {
        s_stat_y = csbi.dwCursorPosition.Y;
        printf("\n");
        fflush(stdout);
    }

    SHORT w = csbi.dwSize.X;
    if (w < 40) w = 78;
    if (w > 78) w = 78;

    if (s_stat_y >= 10) write_buf_row(hOut, (SHORT)(s_stat_y - 10), w, shm->time_row);
    if (s_stat_y >= 5) write_buf_row(hOut, (SHORT)(s_stat_y - 5), w, shm->pool_row);
    if (s_stat_y >= 2) write_buf_row(hOut, (SHORT)(s_stat_y - 2), w, shm->plan_row);

    if (final_flush) {
        write_buf_row(hOut, s_stat_y, w, "");
        COORD endp = { 0, s_stat_y };
        SetConsoleCursorPosition(hOut, endp);
        s_stat_y = -1;
    } else {
        write_buf_row(hOut, s_stat_y, w, shm->stat_row);
    }
}

static HANDLE g_hJob = NULL;
static HANDLE g_hMainChild = NULL;

static BOOL WINAPI cli_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT) {
        if (g_hMainChild != NULL) {
            WaitForSingleObject(g_hMainChild, 250U);
        }
        if (g_hJob != NULL) {
            TerminateJobObject(g_hJob, 130U);
        }
        return TRUE;
    }
    return FALSE;
}

static void build_quoted_args(int argc, char **argv, char *dst, size_t cap) {
    size_t pos = 0U;
    dst[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (pos + 4U >= cap) break;
        dst[pos++] = ' ';
        dst[pos++] = '"';
        size_t bs = 0U;
        for (size_t k = 0U; arg[k] != '\0'; ++k) {
            if (arg[k] == '\\') {
                bs++;
            } else if (arg[k] == '"') {
                size_t emit_bs = bs * 2U + 1U;
                if (pos + emit_bs + 2U >= cap) break;
                for (size_t b = 0U; b < emit_bs; ++b) dst[pos++] = '\\';
                dst[pos++] = '"';
                bs = 0U;
            } else {
                if (pos + bs + 3U >= cap) break;
                for (size_t b = 0U; b < bs; ++b) dst[pos++] = '\\';
                bs = 0U;
                dst[pos++] = arg[k];
            }
        }
        if (pos + bs + 2U >= cap) break;
        for (size_t b = 0U; b < bs; ++b) dst[pos++] = '\\';
        dst[pos++] = '"';
        dst[pos] = '\0';
    }
}

int main(int argc, char **argv) {
    char exe_path[MAX_PATH], exe_dir[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    if (len == 0U || len >= MAX_PATH) return 1;
    snprintf(exe_dir, sizeof(exe_dir), "%s", exe_path);
    char *slash = strrchr(exe_dir, '\\');
    if (slash != NULL) *slash = '\0';

    char shm_name[64];
    snprintf(shm_name, sizeof(shm_name), "Local\\EnsharkCliTui_%lu", (unsigned long)GetCurrentProcessId());
    HANDLE hMap = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(SharkShmTelemetry), shm_name);
    SharkShmTelemetry *shm = (hMap != NULL)
        ? (SharkShmTelemetry *)MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharkShmTelemetry)) : NULL;
    if (shm != NULL) memset(shm, 0, sizeof(*shm));
    SetEnvironmentVariableA("ENSHARK_CLI_SHM", shm_name);

    char user_args[4096], cmd_line[8192], work_dir[MAX_PATH + 32];
    char py_same[MAX_PATH + 64], py_parent[MAX_PATH + 64], rel_core[MAX_PATH + 64];
    build_quoted_args(argc, argv, user_args, sizeof(user_args));
    snprintf(py_same, sizeof(py_same), "%s\\commands\\shark_pack.py", exe_dir);
    snprintf(py_parent, sizeof(py_parent), "%s\\..\\commands\\shark_pack.py", exe_dir);
    snprintf(rel_core, sizeof(rel_core), "%s\\shark_engine_core.exe", exe_dir);

    if (GetFileAttributesA(py_same) != INVALID_FILE_ATTRIBUTES) {
        snprintf(work_dir, sizeof(work_dir), "%s\\commands", exe_dir);
        snprintf(cmd_line, sizeof(cmd_line), "python -u shark_pack.py%s", user_args);
    } else if (GetFileAttributesA(py_parent) != INVALID_FILE_ATTRIBUTES) {
        snprintf(work_dir, sizeof(work_dir), "%s\\..\\commands", exe_dir);
        snprintf(cmd_line, sizeof(cmd_line), "python -u shark_pack.py%s", user_args);
    } else if (GetFileAttributesA(rel_core) != INVALID_FILE_ATTRIBUTES) {
        snprintf(work_dir, sizeof(work_dir), "%s", exe_dir);
        snprintf(cmd_line, sizeof(cmd_line), "\"%s\"%s", rel_core, user_args);
    } else {
        fprintf(stderr, "[ERROR] Neither commands\\shark_pack.py nor shark_engine_core.exe found for %s\n", exe_dir);
        if (shm) UnmapViewOfFile(shm);
        if (hMap) CloseHandle(hMap);
        return 1;
    }

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));

    g_hJob = CreateJobObjectA(NULL, NULL);
    if (g_hJob != NULL) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli;
        memset(&jeli, 0, sizeof(jeli));
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_BREAKAWAY_OK;
        SetInformationJobObject(g_hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }

    SetConsoleCtrlHandler(cli_ctrl_handler, TRUE);
    if (!CreateProcessA(NULL, cmd_line, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, work_dir, &si, &pi)) {
        fprintf(stderr, "[ERROR] Failed to launch Shark engine (err=%lu).\n", (unsigned long)GetLastError());
        if (g_hJob != NULL) CloseHandle(g_hJob);
        if (shm) UnmapViewOfFile(shm);
        if (hMap) CloseHandle(hMap);
        return 1;
    }
    g_hMainChild = pi.hProcess;
    if (g_hJob != NULL) {
        AssignProcessToJobObject(g_hJob, pi.hProcess);
    }
    ResumeThread(pi.hThread);

    uint32_t last_seq = 0U;

    while (WaitForSingleObject(pi.hProcess, 10U) == WAIT_TIMEOUT) {
        if (shm != NULL && shm->active != 0U && shm->seq != last_seq) {
            bool is_done = (shm->active == 2U);
            last_seq = shm->seq;
            render_shm_lines(shm, is_done);
            if (is_done) shm->active = 0U;
        }
    }
    if (shm != NULL && shm->active == 2U) {
        render_shm_lines(shm, true);
        shm->active = 0U;
    }

    DWORD exit_code = 0;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    g_hMainChild = NULL;
    if (g_hJob != NULL) {
        TerminateJobObject(g_hJob, exit_code);
        CloseHandle(g_hJob);
        g_hJob = NULL;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (shm != NULL) UnmapViewOfFile(shm);
    if (hMap) CloseHandle(hMap);
    return (int)exit_code;
}
