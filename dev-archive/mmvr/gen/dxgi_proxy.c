/* ==========================================================================
 * GENERATED FILE - do not edit by hand. Re-run gen_proxy.py instead.
 * Generator: lanes plugin, tools/proxy-gen/gen_proxy.py
 * Source export table: C:\Windows\System32\dxgi.dll
 * Architecture: x64   Exports: 19
 *
 * A pass-through proxy for dxgi.dll. Every export of the real dll is
 * re-exported with the same name and ordinal. The first call of each export is
 * written to the log; after that the stub is a plain jump to the real function.
 * This file is long only because of the one-stub-per-export list at the bottom.
 * ========================================================================== */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---- Settings ------------------------------------------------------------ */
#define PROXY_DLL_FILE    L"dxgi.dll"                 /* dll we stand in for     */
#define REAL_DLL_OVERRIDE NULL              /* NULL = system directory */
#define LOG_FILE_NAME     L"mmvr_proxy_log.txt"  /* written next to the exe */
#define LOG_TAG           "mmvr dxgi.dll proxy"
#define EXPORT_COUNT      19
#define LOG_LINE_MAX      2048
#define PATH_CHARS        (MAX_PATH * 2)

/* ---- Export list (index order matches the stubs and the .def file) ------ */
typedef struct {
    WORD ordinal;
    const char *name;   /* NULL for an ordinal-only (NONAME) export */
} ExportInfo;

static const ExportInfo EXPORTS[EXPORT_COUNT] = {
    /*   0 */ {    1, "ApplyCompatResolutionQuirking" },
    /*   1 */ {    2, "CompatString" },
    /*   2 */ {    3, "CompatValue" },
    /*   3 */ {    4, "DXGIDumpJournal" },
    /*   4 */ {    5, "PIXBeginCapture" },
    /*   5 */ {    6, "PIXEndCapture" },
    /*   6 */ {    7, "PIXGetCaptureState" },
    /*   7 */ {    8, "SetAppCompatStringPointer" },
    /*   8 */ {    9, "UpdateHMDEmulationStatus" },
    /*   9 */ {   10, "CreateDXGIFactory" },
    /*  10 */ {   11, "CreateDXGIFactory1" },
    /*  11 */ {   12, "CreateDXGIFactory2" },
    /*  12 */ {   13, "DXGID3D10CreateDevice" },
    /*  13 */ {   14, "DXGID3D10CreateLayeredDevice" },
    /*  14 */ {   15, "DXGID3D10GetLayeredDeviceSize" },
    /*  15 */ {   16, "DXGID3D10RegisterLayers" },
    /*  16 */ {   17, "DXGIDeclareAdapterRemovalSupport" },
    /*  17 */ {   18, "DXGIGetDebugInterface1" },
    /*  18 */ {   19, "DXGIReportAdapterConfiguration" },
};

/* Shared with the assembly stubs, so they must not be 'static'. */
__attribute__((used)) void *proxy_real[EXPORT_COUNT];        /* real addresses       */
__attribute__((used)) char proxy_seen[EXPORT_COUNT]; /* 1 = already logged */

static HMODULE g_real_dll = NULL;
static HANDLE g_log = INVALID_HANDLE_VALUE;

/* ---- Logging -------------------------------------------------------------- */

/* Open "<exe folder>\<log name>" for appending, or %TEMP% if that fails. */
static void log_open(void) {
    WCHAR path[PATH_CHARS];
    DWORD len = GetModuleFileNameW(NULL, path, PATH_CHARS);
    if (len > 0 && len < PATH_CHARS) {
        WCHAR *slash = wcsrchr(path, L'\\');
        if (slash && (size_t)(slash + 1 - path) + wcslen(LOG_FILE_NAME) < PATH_CHARS) {
            wcscpy(slash + 1, LOG_FILE_NAME);
            g_log = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        }
    }
    if (g_log == INVALID_HANDLE_VALUE) {
        len = GetTempPathW(PATH_CHARS, path);
        if (len > 0 && len + wcslen(LOG_FILE_NAME) < PATH_CHARS) {
            wcscat(path, LOG_FILE_NAME);
            g_log = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        }
    }
}

/* Write one timestamped line. Each line is a single unbuffered WriteFile, so it
 * is on disk immediately (the equivalent of fflush after every line) and lines
 * from different threads never interleave. */
static void log_line(const char *fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char line[LOG_LINE_MAX];
    SYSTEMTIME now;
    GetLocalTime(&now);
    int used = snprintf(line, sizeof line, "[%04u-%02u-%02u %02u:%02u:%02u.%03u] ",
                        now.wYear, now.wMonth, now.wDay,
                        now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    if (used < 0) return;
    va_list args;
    va_start(args, fmt);
    int body = vsnprintf(line + used, sizeof line - used, fmt, args);
    va_end(args);
    if (body < 0) return;
    used += body;
    if (used > (int)sizeof line - 3) used = (int)sizeof line - 3; /* truncated: keep room for CRLF */
    line[used++] = '\r';
    line[used++] = '\n';
    DWORD written;
    WriteFile(g_log, line, (DWORD)used, &written, NULL);
}

static void to_utf8(const WCHAR *wide, char *out, int out_size) {
    if (!WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, out_size, NULL, NULL))
        strcpy(out, "?");
}

/* ---- Called by the assembly stubs on the first call of an export --------- */
static void proxy_init(void);

#ifdef _WIN64
/* Stand-in for an export called before the real dll could be loaded. */
static INT_PTR proxy_early_return_zero(void) { return 0; }
#endif

__attribute__((used)) void proxy_first_call(unsigned index) {
    if (index >= EXPORT_COUNT) return;
    /* An export can be called BEFORE our DllMain has run: on 2026-09-17 Windows' app-compat
     * shim (AcGenral.dll) called dxgi's SetAppCompatStringPointer while a game was still loading
     * us, found an empty address table and jumped to 0. So make sure we are set up first.
     * The "seen" flag is set only after that, so no other thread can take the fast path
     * through an empty table. */
    proxy_init();
    if (!proxy_real[index]) {
#ifdef _WIN64
        /* Too early for the real dll (loading it inside the loader fails with error 1168).
         * Answer this one call with 0 instead of jumping to address 0, and do NOT mark the
         * export as seen, so the next call retries. x64 only: a 32-bit stdcall export must
         * pop its own arguments, so a generic "return 0" would corrupt the caller's stack. */
        proxy_real[index] = (void *)proxy_early_return_zero;
        log_line("early call to export #%u before the real dll could load: returned 0",
                 EXPORTS[index].ordinal);
        return;
#endif
    }
    if (__sync_lock_test_and_set(&proxy_seen[index], 1) != 0) /* atomic test-and-set */
        return; /* another thread logged it a moment ago */
    const ExportInfo *e = &EXPORTS[index];
    DWORD err = GetLastError(); /* keep the game's last-error value intact */
    if (e->name)
        log_line("first call: %s (ordinal %u) thread %lu", e->name, e->ordinal,
                 GetCurrentThreadId());
    else
        log_line("first call: ordinal-only export #%u thread %lu", e->ordinal,
                 GetCurrentThreadId());
    if (!proxy_real[index])
        log_line("  ERROR: no real address for this export - the call will crash");
    SetLastError(err);
}

/* ---- Load the real dll and fill the address table ----------------------- */
static void load_real_dll(void) {
    WCHAR path[PATH_CHARS];
    const WCHAR *override = REAL_DLL_OVERRIDE;
    if (override) {
        wcsncpy(path, override, PATH_CHARS - 1);
        path[PATH_CHARS - 1] = 0;
    } else {
        UINT n = GetSystemDirectoryW(path, PATH_CHARS);
        if (n == 0 || n + 1 + wcslen(PROXY_DLL_FILE) >= PATH_CHARS) {
            log_line("FATAL: GetSystemDirectoryW failed (error %lu)", GetLastError());
            return;
        }
        wcscat(path, L"\\");
        wcscat(path, PROXY_DLL_FILE);
    }
    char path_utf8[PATH_CHARS];
    to_utf8(path, path_utf8, sizeof path_utf8);

    g_real_dll = LoadLibraryW(path);
    if (!g_real_dll) {
        log_line("FATAL: could not load real dll %s (error %lu)", path_utf8, GetLastError());
        return;
    }
    int missing = 0;
    for (int i = 0; i < EXPORT_COUNT; i++) {
        const char *lookup = EXPORTS[i].name ? EXPORTS[i].name
                                             : (const char *)MAKEINTRESOURCEA(EXPORTS[i].ordinal);
        proxy_real[i] = (void *)GetProcAddress(g_real_dll, lookup);
        if (!proxy_real[i]) {
            missing++;
            if (EXPORTS[i].name)
                log_line("WARNING: real dll has no export %s", EXPORTS[i].name);
            else
                log_line("WARNING: real dll has no ordinal #%u", EXPORTS[i].ordinal);
        }
    }
    log_line("real dll: %s (loaded at %p), %d of %d exports resolved",
             path_utf8, (void *)g_real_dll, EXPORT_COUNT - missing, EXPORT_COUNT);
}

/* Open the log and load the real dll exactly once, from whichever comes first:
 * DllMain, or an export being called early (see proxy_first_call). */
static INIT_ONCE g_init_once = INIT_ONCE_STATIC_INIT;

static volatile LONG g_loading = 0; /* 1 while some thread is inside load_real_dll */

static BOOL CALLBACK proxy_log_once(PINIT_ONCE once, PVOID param, PVOID *context) {
    (void)once; (void)param; (void)context;
    log_open();
    WCHAR exe[PATH_CHARS];
    char exe_utf8[PATH_CHARS];
    if (!GetModuleFileNameW(NULL, exe, PATH_CHARS)) exe[0] = 0;
    to_utf8(exe, exe_utf8, sizeof exe_utf8);
    log_line("=== %s attached, PID %lu, exe %s ===", LOG_TAG,
             GetCurrentProcessId(), exe_utf8);
    return TRUE;
}

/* The log opens once. Loading the real dll is RETRIED until it works, because the
 * very first attempt can come too early (inside the loader) and fail with error 1168. */
static void proxy_init(void) {
    DWORD err = GetLastError();
    InitOnceExecuteOnce(&g_init_once, proxy_log_once, NULL, NULL);
    /* No lock is held while loading: loading the real dll can call straight back into
     * one of OUR exports (the app-compat shim does exactly that for dxgi), and a lock
     * here deadlocked a game on 2026-09-17. A caller that finds a load already in progress
     * simply goes on without the real dll for that one call. */
    if (!g_real_dll && InterlockedCompareExchange(&g_loading, 1, 0) == 0) {
        if (!g_real_dll) load_real_dll();
        InterlockedExchange(&g_loading, 0);
    }
    SetLastError(err);
}

extern void mmvr_on_attach(HINSTANCE);
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        proxy_init(); mmvr_on_attach(self);
    } else if (reason == DLL_PROCESS_DETACH) {
        /* reserved != NULL means the whole process is exiting: do not unload anything. */
        log_line("=== %s detached (%s) ===", LOG_TAG,
                 reserved ? "process exit" : "FreeLibrary");
        if (!reserved && g_real_dll) FreeLibrary(g_real_dll);
        if (g_log != INVALID_HANDLE_VALUE) {
            CloseHandle(g_log);
            g_log = INVALID_HANDLE_VALUE;
        }
    }
    return TRUE;
}

/* ---- Assembly ------------------------------------------------------------- */

/* Shared first-call path (64-bit).
 * On entry: eax = export index; the stack is exactly as the game left it
 * (return address on top, so rsp is 8 past a 16-byte boundary).
 * Windows x64 passes the first four arguments in rcx, rdx, r8, r9 (integers)
 * or xmm0..xmm3 (floats); everything past that is already on the stack and we
 * leave it untouched. rax, r10 and r11 carry no arguments, so we may use them. */
__asm__(
"  .text\n"
"  .set PTR_SIZE, 8\n"
"  .set SHADOW_SPACE, 0x20\n"     /* 4 x 8 bytes the callee may use, required by Windows x64 */
"  .set XMM_SAVE, 0x40\n"         /* 4 x 16 bytes for xmm0..xmm3 */
"  .set INDEX_SLOT, 0x60\n"       /* where the export index is kept across the call */
"  .set FRAME_SIZE, 0x68\n"       /* 0x20 + 0x40 + 8; with the 4 pushes below this re-aligns rsp to 16 */
"  .p2align 4\n"
"proxy_slow_path:\n"
"  pushq %rcx\n"
"  pushq %rdx\n"
"  pushq %r8\n"
"  pushq %r9\n"
"  subq $FRAME_SIZE, %rsp\n"
"  movdqu %xmm0, SHADOW_SPACE+0x00(%rsp)\n"
"  movdqu %xmm1, SHADOW_SPACE+0x10(%rsp)\n"
"  movdqu %xmm2, SHADOW_SPACE+0x20(%rsp)\n"
"  movdqu %xmm3, SHADOW_SPACE+0x30(%rsp)\n"
"  movq %rax, INDEX_SLOT(%rsp)\n"
"  movl %eax, %ecx\n"
"  call proxy_first_call\n"
"  movdqu SHADOW_SPACE+0x00(%rsp), %xmm0\n"
"  movdqu SHADOW_SPACE+0x10(%rsp), %xmm1\n"
"  movdqu SHADOW_SPACE+0x20(%rsp), %xmm2\n"
"  movdqu SHADOW_SPACE+0x30(%rsp), %xmm3\n"
"  movq INDEX_SLOT(%rsp), %rax\n"
"  addq $FRAME_SIZE, %rsp\n"
"  popq %r9\n"
"  popq %r8\n"
"  popq %rdx\n"
"  popq %rcx\n"
"  leaq proxy_real(%rip), %r11\n"
"  jmp *(%r11,%rax,PTR_SIZE)\n"
);

/* One stub per export: already seen -> jump to the real function; otherwise
 * put the index where the shared first-call path expects it and go there. */
__asm__(
"  .text\n"
"  /* [0] ApplyCompatResolutionQuirking */\n"
"  .globl proxy_stub_0\n"
"  .p2align 4\n"
"proxy_stub_0:\n"
"  cmpb $0, proxy_seen+0(%rip)\n"
"  je proxy_slow_0\n"
"  jmp *proxy_real+0*PTR_SIZE(%rip)\n"
"proxy_slow_0:\n"
"  movl $0, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [1] CompatString */\n"
"  .globl proxy_stub_1\n"
"  .p2align 4\n"
"proxy_stub_1:\n"
"  cmpb $0, proxy_seen+1(%rip)\n"
"  je proxy_slow_1\n"
"  jmp *proxy_real+1*PTR_SIZE(%rip)\n"
"proxy_slow_1:\n"
"  movl $1, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [2] CompatValue */\n"
"  .globl proxy_stub_2\n"
"  .p2align 4\n"
"proxy_stub_2:\n"
"  cmpb $0, proxy_seen+2(%rip)\n"
"  je proxy_slow_2\n"
"  jmp *proxy_real+2*PTR_SIZE(%rip)\n"
"proxy_slow_2:\n"
"  movl $2, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [3] DXGIDumpJournal */\n"
"  .globl proxy_stub_3\n"
"  .p2align 4\n"
"proxy_stub_3:\n"
"  cmpb $0, proxy_seen+3(%rip)\n"
"  je proxy_slow_3\n"
"  jmp *proxy_real+3*PTR_SIZE(%rip)\n"
"proxy_slow_3:\n"
"  movl $3, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [4] PIXBeginCapture */\n"
"  .globl proxy_stub_4\n"
"  .p2align 4\n"
"proxy_stub_4:\n"
"  cmpb $0, proxy_seen+4(%rip)\n"
"  je proxy_slow_4\n"
"  jmp *proxy_real+4*PTR_SIZE(%rip)\n"
"proxy_slow_4:\n"
"  movl $4, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [5] PIXEndCapture */\n"
"  .globl proxy_stub_5\n"
"  .p2align 4\n"
"proxy_stub_5:\n"
"  cmpb $0, proxy_seen+5(%rip)\n"
"  je proxy_slow_5\n"
"  jmp *proxy_real+5*PTR_SIZE(%rip)\n"
"proxy_slow_5:\n"
"  movl $5, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [6] PIXGetCaptureState */\n"
"  .globl proxy_stub_6\n"
"  .p2align 4\n"
"proxy_stub_6:\n"
"  cmpb $0, proxy_seen+6(%rip)\n"
"  je proxy_slow_6\n"
"  jmp *proxy_real+6*PTR_SIZE(%rip)\n"
"proxy_slow_6:\n"
"  movl $6, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [7] SetAppCompatStringPointer */\n"
"  .globl proxy_stub_7\n"
"  .p2align 4\n"
"proxy_stub_7:\n"
"  cmpb $0, proxy_seen+7(%rip)\n"
"  je proxy_slow_7\n"
"  jmp *proxy_real+7*PTR_SIZE(%rip)\n"
"proxy_slow_7:\n"
"  movl $7, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [8] UpdateHMDEmulationStatus */\n"
"  .globl proxy_stub_8\n"
"  .p2align 4\n"
"proxy_stub_8:\n"
"  cmpb $0, proxy_seen+8(%rip)\n"
"  je proxy_slow_8\n"
"  jmp *proxy_real+8*PTR_SIZE(%rip)\n"
"proxy_slow_8:\n"
"  movl $8, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [9] CreateDXGIFactory */\n"
"  .globl proxy_stub_9\n"
"  .p2align 4\n"
"proxy_stub_9:\n"
"  cmpb $0, proxy_seen+9(%rip)\n"
"  je proxy_slow_9\n"
"  jmp *proxy_real+9*PTR_SIZE(%rip)\n"
"proxy_slow_9:\n"
"  movl $9, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [10] CreateDXGIFactory1 */\n"
"  .globl proxy_stub_10\n"
"  .p2align 4\n"
"proxy_stub_10:\n"
"  cmpb $0, proxy_seen+10(%rip)\n"
"  je proxy_slow_10\n"
"  jmp *proxy_real+10*PTR_SIZE(%rip)\n"
"proxy_slow_10:\n"
"  movl $10, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [11] CreateDXGIFactory2 */\n"
"  .globl proxy_stub_11\n"
"  .p2align 4\n"
"proxy_stub_11:\n"
"  cmpb $0, proxy_seen+11(%rip)\n"
"  je proxy_slow_11\n"
"  jmp *proxy_real+11*PTR_SIZE(%rip)\n"
"proxy_slow_11:\n"
"  movl $11, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [12] DXGID3D10CreateDevice */\n"
"  .globl proxy_stub_12\n"
"  .p2align 4\n"
"proxy_stub_12:\n"
"  cmpb $0, proxy_seen+12(%rip)\n"
"  je proxy_slow_12\n"
"  jmp *proxy_real+12*PTR_SIZE(%rip)\n"
"proxy_slow_12:\n"
"  movl $12, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [13] DXGID3D10CreateLayeredDevice */\n"
"  .globl proxy_stub_13\n"
"  .p2align 4\n"
"proxy_stub_13:\n"
"  cmpb $0, proxy_seen+13(%rip)\n"
"  je proxy_slow_13\n"
"  jmp *proxy_real+13*PTR_SIZE(%rip)\n"
"proxy_slow_13:\n"
"  movl $13, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [14] DXGID3D10GetLayeredDeviceSize */\n"
"  .globl proxy_stub_14\n"
"  .p2align 4\n"
"proxy_stub_14:\n"
"  cmpb $0, proxy_seen+14(%rip)\n"
"  je proxy_slow_14\n"
"  jmp *proxy_real+14*PTR_SIZE(%rip)\n"
"proxy_slow_14:\n"
"  movl $14, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [15] DXGID3D10RegisterLayers */\n"
"  .globl proxy_stub_15\n"
"  .p2align 4\n"
"proxy_stub_15:\n"
"  cmpb $0, proxy_seen+15(%rip)\n"
"  je proxy_slow_15\n"
"  jmp *proxy_real+15*PTR_SIZE(%rip)\n"
"proxy_slow_15:\n"
"  movl $15, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [16] DXGIDeclareAdapterRemovalSupport */\n"
"  .globl proxy_stub_16\n"
"  .p2align 4\n"
"proxy_stub_16:\n"
"  cmpb $0, proxy_seen+16(%rip)\n"
"  je proxy_slow_16\n"
"  jmp *proxy_real+16*PTR_SIZE(%rip)\n"
"proxy_slow_16:\n"
"  movl $16, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [17] DXGIGetDebugInterface1 */\n"
"  .globl proxy_stub_17\n"
"  .p2align 4\n"
"proxy_stub_17:\n"
"  cmpb $0, proxy_seen+17(%rip)\n"
"  je proxy_slow_17\n"
"  jmp *proxy_real+17*PTR_SIZE(%rip)\n"
"proxy_slow_17:\n"
"  movl $17, %eax\n"
"  jmp proxy_slow_path\n"
"  /* [18] DXGIReportAdapterConfiguration */\n"
"  .globl proxy_stub_18\n"
"  .p2align 4\n"
"proxy_stub_18:\n"
"  cmpb $0, proxy_seen+18(%rip)\n"
"  je proxy_slow_18\n"
"  jmp *proxy_real+18*PTR_SIZE(%rip)\n"
"proxy_slow_18:\n"
"  movl $18, %eax\n"
"  jmp proxy_slow_path\n"
);
