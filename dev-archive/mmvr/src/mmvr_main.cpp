// mmvr_main.cpp: start-up (DPI awareness), the log, and mmvr\mmvr.ini.
#include "mmvr.h"
#include <stdio.h>
#include <stdarg.h>
#define JITTERLOG_IMPLEMENTATION
#include "begone/jitterlog.h"   // BeG0nE Camera Jitter recorder (PROTOCOL 18): writes only while VR is on

static char g_dir[MAX_PATH];
static char g_ini[MAX_PATH];
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_log_cs;

const char* mmvr_dir() { return g_dir; }

void mmvr_log(const char* fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char buf[1024];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = snprintf(buf, sizeof buf, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt);
    n += vsnprintf(buf + n, sizeof buf - n - 2, fmt, a);
    va_end(a);
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\r'; buf[n++] = '\n';
    EnterCriticalSection(&g_log_cs);
    DWORD w; WriteFile(g_log, buf, n, &w, NULL);
    LeaveCriticalSection(&g_log_cs);
}

int cfg_int(const char* key, int def) { return (int)GetPrivateProfileIntA("mmvr", key, def, g_ini); }
float cfg_float(const char* key, float def) {
    char b[64]; GetPrivateProfileStringA("mmvr", key, "", b, sizeof b, g_ini);
    return b[0] ? (float)atof(b) : def;
}
void cfg_str(const char* key, const char* def, char* out, int n) { GetPrivateProfileStringA("mmvr", key, def, out, n, g_ini); }

// Windows display scaling: off by default for Mad Max (its /windowed /widthW /heightW switches already give an
// exact 1280x720 client at 100% scaling, measured 2026-11-24). dpi_aware=1 declares the process DPI-aware.
static void make_dpi_aware() {
    HMODULE u = GetModuleHandleA("user32.dll");
    if (!u) u = LoadLibraryA("user32.dll");
    typedef BOOL (WINAPI *SetCtx)(HANDLE);
    SetCtx f = u ? (SetCtx)GetProcAddress(u, "SetProcessDpiAwarenessContext") : NULL;
    BOOL ok = f ? f((HANDLE)-4 /* PER_MONITOR_AWARE_V2 */) : FALSE;
    mmvr_log("DPI awareness per-monitor v2: %s (error %lu)", ok ? "set" : "NOT set", ok ? 0 : GetLastError());
}

extern "C" void mmvr_on_attach(HINSTANCE self) {
    (void)self;
    InitializeCriticalSection(&g_log_cs);
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
    char* slash = strrchr(exe, '\\'); if (slash) *slash = 0;
    snprintf(g_dir, sizeof g_dir, "%s\\mmvr", exe);
    snprintf(g_ini, sizeof g_ini, "%s\\mmvr.ini", g_dir);
    CreateDirectoryA(g_dir, NULL);
    char logp[MAX_PATH]; snprintf(logp, sizeof logp, "%s\\mmvr.log", g_dir);
    g_log = CreateFileA(logp, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    mmvr_log("=== mmvr attached, PID %lu ===", GetCurrentProcessId());
    if (cfg_int("dpi_aware", 0)) make_dpi_aware();
    if (cfg_int("vr", 1) && cfg_int("stereo", 1)) stereo_install();
    // The OpenXR loader reads XR_RUNTIME_JSON when the instance is made; an ini value points one game at a
    // runtime (the OpenXR Simulator) without changing the PC-wide active runtime.
    char raw[MAX_PATH], rt[MAX_PATH]; cfg_str("runtime_json", "", raw, sizeof raw);
    ExpandEnvironmentStringsA(raw, rt, sizeof rt);   // the ini says %LOCALAPPDATA%\..., never a home-folder path
    // env=NAME=VALUE;NAME=VALUE sets variables for this process only, before the OpenXR loader starts: used to
    // switch off one implicit OpenXR layer (each names its own disable variable in its json) without touching
    // the PC-wide layer list.
    char env[1024]; cfg_str("env", "", env, sizeof env);
    for (char* tok = strtok(env, ";"); tok; tok = strtok(NULL, ";")) {
        char* eq = strchr(tok, '=');
        if (!eq) continue;
        *eq = 0; SetEnvironmentVariableA(tok, eq + 1);
        mmvr_log("env %s=%s", tok, eq + 1);
    }
    if (rt[0]) { SetEnvironmentVariableA("XR_RUNTIME_JSON", rt); mmvr_log("XR_RUNTIME_JSON set from the ini: %s", raw); }
}
