// mmvr_probe.cpp: PROBE (build b003). Who fills the frame constants and the per-object WorldViewProj, from which
// thread, through which call stack. Its own file so it can be archived once the camera and the per-view render call
// are found. On only with probe=1 in mmvr.ini.
//
// Hooks the immediate context's Map (vtable 14), Unmap (15), UpdateSubresource (48) and VSSetConstantBuffers (7).
// For each constant buffer written it keeps the size and, per call stack (8 return addresses inside MadMax.exe),
// a count. Every kReportFrames game frames it logs: writes per frame by size, the threads, and the top stacks
// (as RVAs, so they can be looked up in the exe statically). For a 512-byte buffer (the VS GlobalConstants, reader
// job 1) it also logs Globals[0..3] (ViewProjection) and Globals[9] (eye position) as written.
#include "mmvr.h"
#include <intrin.h>
#include <stdio.h>
#include <string.h>

static const unsigned kReportFrames = 300;      // one report every 300 game frames (~5 s at 60 fps)
static const unsigned kReports = 4;             // then the probe goes quiet (the log stays small)
static const int kStackDepth = 12;            // b004: 12 (b003: 8 stopped short of the thread entry)
static const int kMaxStacks = 256;
static const int kTopStacks = 12;
static const UINT kGlobalsVsBytes = 512;        // VS GlobalConstants: float4 Globals[20] + float4x4 ShadowTransform[3]
static const int kTrackedMaps = 64;

typedef HRESULT (STDMETHODCALLTYPE *MapFn)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
typedef void (STDMETHODCALLTYPE *UnmapFn)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
typedef void (STDMETHODCALLTYPE *UpdateSubFn)(ID3D11DeviceContext*, ID3D11Resource*, UINT, const D3D11_BOX*, const void*, UINT, UINT);
typedef void (STDMETHODCALLTYPE *VSSetCBFn)(ID3D11DeviceContext*, UINT, UINT, ID3D11Buffer* const*);
static MapFn o_Map; static UnmapFn o_Unmap; static UpdateSubFn o_UpdateSub; static VSSetCBFn o_VSSetCB;

static ULONG_PTR g_base, g_end;                 // MadMax.exe image
static CRITICAL_SECTION g_cs;
static volatile LONG g_on = 0;
static unsigned g_reports = 0;
static unsigned g_skip = 0;                     // probe_start_frames: frames to let pass first (loading, title)

struct Stack { ULONG_PTR rva[kStackDepth]; UINT size; DWORD tid; unsigned count; char kind; };
static Stack g_stacks[kMaxStacks];
static int g_nstacks = 0;
static unsigned g_writes_by_size[8];            // 64,96,128,192,256,512,other-small,other-big
static unsigned g_b0_binds = 0, g_frames = 0;
struct Mapped { ID3D11Resource* r; void* p; UINT size; };
static Mapped g_maps[kTrackedMaps];
static float g_last_globals[40];                // Globals[0..9] of the newest 512-byte write
static bool g_have_globals = false;

static UINT cb_size(ID3D11Resource* r) {
    D3D11_RESOURCE_DIMENSION dim; r->GetType(&dim);
    if (dim != D3D11_RESOURCE_DIMENSION_BUFFER) return 0;
    D3D11_BUFFER_DESC d; ((ID3D11Buffer*)r)->GetDesc(&d);
    return (d.BindFlags & D3D11_BIND_CONSTANT_BUFFER) ? d.ByteWidth : 0;
}

static int size_slot(UINT s) {
    switch (s) { case 64: return 0; case 96: return 1; case 128: return 2; case 192: return 3; case 256: return 4; case 512: return 5; }
    return s < 512 ? 6 : 7;
}

// Caller stack inside the exe: return addresses of our caller and up, as RVAs (0 for frames outside the exe).
static void note_stack(UINT size, char kind) {
    void* fr[kStackDepth + 2] = {};
    USHORT n = RtlCaptureStackBackTrace(2, kStackDepth, fr, NULL);
    Stack s = {}; s.size = size; s.tid = GetCurrentThreadId(); s.kind = kind;
    for (int i = 0; i < n && i < kStackDepth; i++) {
        ULONG_PTR a = (ULONG_PTR)fr[i];
        s.rva[i] = (a >= g_base && a < g_end) ? a - g_base : 0;
    }
    for (int i = 0; i < g_nstacks; i++) {
        Stack& t = g_stacks[i];
        if (t.size == s.size && t.tid == s.tid && t.kind == s.kind && !memcmp(t.rva, s.rva, sizeof s.rva)) { t.count++; return; }
    }
    if (g_nstacks < kMaxStacks) { s.count = 1; g_stacks[g_nstacks++] = s; }
}

static void note_write(UINT size, char kind) {
    g_writes_by_size[size_slot(size)]++;
    note_stack(size, kind);
}

static void keep_globals(const void* p) {
    memcpy(g_last_globals, p, sizeof g_last_globals);
    g_have_globals = true;
}

static HRESULT STDMETHODCALLTYPE hk_Map(ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub, D3D11_MAP t, UINT f, D3D11_MAPPED_SUBRESOURCE* m) {
    HRESULT hr = o_Map(c, r, sub, t, f, m);
    if (g_on && SUCCEEDED(hr) && m && r) {
        UINT s = cb_size(r);
        if (s) {
            EnterCriticalSection(&g_cs);
            for (int i = 0; i < kTrackedMaps; i++) if (!g_maps[i].r) { g_maps[i].r = r; g_maps[i].p = m->pData; g_maps[i].size = s; break; }
            note_write(s, 'M');
            LeaveCriticalSection(&g_cs);
        }
    }
    return hr;
}

static void STDMETHODCALLTYPE hk_Unmap(ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub) {
    if (g_on && r) {
        EnterCriticalSection(&g_cs);
        for (int i = 0; i < kTrackedMaps; i++)
            if (g_maps[i].r == r) {
                if (g_maps[i].size == kGlobalsVsBytes && g_maps[i].p) keep_globals(g_maps[i].p);
                g_maps[i].r = NULL; break;
            }
        LeaveCriticalSection(&g_cs);
    }
    o_Unmap(c, r, sub);
}

static void STDMETHODCALLTYPE hk_UpdateSub(ID3D11DeviceContext* c, ID3D11Resource* r, UINT sub, const D3D11_BOX* b, const void* p, UINT rp, UINT dp) {
    if (g_on && r) {
        UINT s = cb_size(r);
        if (s) {
            EnterCriticalSection(&g_cs);
            note_write(s, 'U');
            if (s == kGlobalsVsBytes && p && !b) keep_globals(p);
            LeaveCriticalSection(&g_cs);
        }
    }
    o_UpdateSub(c, r, sub, b, p, rp, dp);
}

static void STDMETHODCALLTYPE hk_VSSetCB(ID3D11DeviceContext* c, UINT start, UINT n, ID3D11Buffer* const* bufs) {
    if (g_on && start == 0 && n > 0 && bufs && bufs[0]) {
        EnterCriticalSection(&g_cs);
        g_b0_binds++;
        LeaveCriticalSection(&g_cs);
    }
    o_VSSetCB(c, start, n, bufs);
}

static void* patch(void* obj, int index, void* fn) {
    void** vt = *(void***)obj;
    void* old = vt[index];
    if (old == fn) return NULL;
    DWORD prot; VirtualProtect(&vt[index], sizeof(void*), PAGE_READWRITE, &prot);
    vt[index] = fn;
    VirtualProtect(&vt[index], sizeof(void*), prot, &prot);
    return old;
}

// The thread's own name (SetThreadDescription; the engine names DrawThread, RenderUpdateThread...), "" when none.
static const char* thread_name(DWORD tid) {
    static DWORD ids[32]; static char names[32][48]; static int n = 0;
    for (int i = 0; i < n; i++) if (ids[i] == tid) return names[i];
    if (n >= 32) return "?";
    ids[n] = tid; names[n][0] = 0;
    typedef HRESULT (WINAPI *GetDescFn)(HANDLE, PWSTR*);
    GetDescFn f = (GetDescFn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetThreadDescription");
    HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, tid);
    PWSTR w = NULL;
    if (f && h && SUCCEEDED(f(h, &w)) && w) { WideCharToMultiByte(CP_UTF8, 0, w, -1, names[n], 48, NULL, NULL); LocalFree(w); }
    if (h) CloseHandle(h);
    return names[n++];
}

static int by_count(const void* a, const void* b) {
    unsigned x = ((const Stack*)a)->count, y = ((const Stack*)b)->count;
    return x < y ? 1 : x > y ? -1 : 0;
}

static void report(DWORD present_tid) {
    static const char* names[8] = { "64", "96", "128", "192", "256", "512", "other<512", "other>512" };
    char line[512]; int n = 0;
    n += snprintf(line + n, sizeof line - n, "probe report %u (%u frames; Present thread %lu): CB writes/frame", g_reports + 1, g_frames, present_tid);
    for (int i = 0; i < 8; i++) if (g_writes_by_size[i]) n += snprintf(line + n, sizeof line - n, " %s:%.1f", names[i], g_writes_by_size[i] / (float)g_frames);
    snprintf(line + n, sizeof line - n, "; VS b0 binds/frame %.1f; %d distinct stacks", g_b0_binds / (float)g_frames, g_nstacks);
    mmvr_log("%s", line);
    qsort(g_stacks, g_nstacks, sizeof(Stack), by_count);
    for (int i = 0; i < g_nstacks && i < kTopStacks; i++) {
        Stack& s = g_stacks[i];
        char st[256]; int k = 0;
        for (int d = 0; d < kStackDepth; d++) k += snprintf(st + k, sizeof st - k, d ? " < %llx" : "%llx", (unsigned long long)s.rva[d]);
        mmvr_log("  %c size %u thread %lu (%s) x%.1f/frame: %s", s.kind, s.size, s.tid, thread_name(s.tid), s.count / (float)g_frames, st);
    }
    // Every 512-byte stack, even when it is not in the top list: that is the GlobalConstants fill.
    for (int i = kTopStacks; i < g_nstacks; i++)
        if (g_stacks[i].size == kGlobalsVsBytes)
            mmvr_log("  (512) %c thread %lu x%.1f/frame: %llx < %llx < %llx < %llx", g_stacks[i].kind, g_stacks[i].tid, g_stacks[i].count / (float)g_frames,
                     (unsigned long long)g_stacks[i].rva[0], (unsigned long long)g_stacks[i].rva[1], (unsigned long long)g_stacks[i].rva[2], (unsigned long long)g_stacks[i].rva[3]);
    if (g_have_globals) {
        const float* g = g_last_globals;
        for (int r = 0; r < 4; r++) mmvr_log("  Globals[%d] = %9.4f %9.4f %9.4f %9.4f", r, g[r * 4], g[r * 4 + 1], g[r * 4 + 2], g[r * 4 + 3]);
        mmvr_log("  Globals[4] = %9.3f %9.3f %9.3f %9.3f", g[16], g[17], g[18], g[19]);
        mmvr_log("  Globals[9] = %9.3f %9.3f %9.3f %9.3f  (eye position, reader: inferred)", g[36], g[37], g[38], g[39]);
    } else {
        mmvr_log("  no 512-byte constant buffer write seen");
    }
    g_nstacks = 0; g_frames = 0; g_b0_binds = 0;
    memset(g_writes_by_size, 0, sizeof g_writes_by_size);
    g_reports++;
}

// Render thread, at each game Present (mmvr_frame.cpp).
void probe_on_present(ID3D11Device* dev) {
    static bool tried = false;
    if (!tried) {
        tried = true;
        if (!cfg_int("probe", 0) || !dev) return;
        HMODULE exe = GetModuleHandleA(NULL);
        IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((char*)exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
        g_base = (ULONG_PTR)exe; g_end = g_base + nt->OptionalHeader.SizeOfImage;
        InitializeCriticalSection(&g_cs);
        ID3D11DeviceContext* ctx = NULL; dev->GetImmediateContext(&ctx);
        if (!ctx) { mmvr_log("probe: no immediate context"); return; }
        o_VSSetCB = (VSSetCBFn)patch(ctx, 7, (void*)hk_VSSetCB);
        o_Map = (MapFn)patch(ctx, 14, (void*)hk_Map);
        o_Unmap = (UnmapFn)patch(ctx, 15, (void*)hk_Unmap);
        o_UpdateSub = (UpdateSubFn)patch(ctx, 48, (void*)hk_UpdateSub);
        ctx->Release();
        if (!o_VSSetCB || !o_Map || !o_Unmap || !o_UpdateSub) { mmvr_log("probe: a context hook failed"); return; }
        g_skip = (unsigned)cfg_int("probe_start_frames", 0);
        mmvr_log("probe: on (exe %llx..%llx); first report after %u + %u frames", (unsigned long long)g_base, (unsigned long long)g_end, g_skip, kReportFrames);
        InterlockedExchange(&g_on, g_skip ? 0 : 1);
        return;
    }
    if (g_skip) {
        if (--g_skip == 0) { mmvr_log("probe: start delay over, recording"); InterlockedExchange(&g_on, 1); }
        return;
    }
    if (!g_on) return;
    EnterCriticalSection(&g_cs);
    if (++g_frames >= kReportFrames) {
        report(GetCurrentThreadId());
        if (g_reports >= kReports) { InterlockedExchange(&g_on, 0); mmvr_log("probe: done (%u reports)", kReports); }
    }
    LeaveCriticalSection(&g_cs);
}
