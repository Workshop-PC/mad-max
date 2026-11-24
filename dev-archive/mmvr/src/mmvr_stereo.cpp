// mmvr_stereo.cpp: true stereo for Mad Max (Apex engine, GOG MadMax.exe). Build b005.
//
// Each eye is drawn on its own every frame: the draw thread's DrawFrame runs twice, once per eye, with the camera
// snapshot that every pass rebuilds its view from shifted to that eye. (Reader job 2, 2026-11-24, static; the
// draw-thread chain measured live by the b004 probe.)
//
//   draw-thread loop 0x8a1aa0: ... call DrawFrame(R) at 0x8a1ad0 ...      <- this call is redirected to dsf_wrapper
//   DrawFrame 0x89f820 rebuilds the main render context (0x8dfc10), the frame constants (0x8dd2f0) and every pass's
//   context from S = [GFX+0x5e8] (GFX = [0x1715f90]). S: camera world 4x4 +0x54 (eye position +0x84), Projection
//   +0x154, View +0x194, ViewProj +0x1d4; row vectors, reversed infinite depth.
//   DrawFrame also does once-per-frame work that must not run twice: two double-buffer flips (0x8fabf0, 0x8faa90)
//   and a countdown (0x89e200). Their calls inside DrawFrame are no-op'd for the FIRST eye only.
//
// Order per frame (draw thread): save S -> shift S to the left eye -> DrawFrame with the three calls skipped ->
// capture the picture -> restore S -> shift S to the right eye -> full DrawFrame -> capture -> restore S.
// b011: each eye's full headset pose and its own off-axis FOV (head_pose=1); head_pose=0 keeps the b005-b010
// position-only shift (half the eye distance along the camera's right axis, the game's own FOV).
#include "mmvr.h"
#include "begone/jitterlog.h"
#include <math.h>
#include <string.h>
#include <stdint.h>

extern volatile LONG g_step_draw;   // mmvr_frame.cpp watchdog: 1 enter, 1e2 shift, 1e3 drawing, 1e4 drawn, 1e5 captured (e = 1 left, 2 right), 9 done

namespace rva {
const uint32_t Site_Loop_DrawFrame = 0x008a1ad0;   // E8 rel32 : call DrawFrame (return address 0x8a1ad5, b004)
const uint32_t DrawFrame           = 0x0089f820;
const uint32_t DrawFrameScanEnd    = 0x0089fc00;   // DrawFrame body searched for the once-per-frame calls
const uint32_t FlipA               = 0x008fabf0;   // idx = 1 - idx (double-buffer flip)
const uint32_t FlipB               = 0x008faa90;   // idx = 1 - idx
const uint32_t Countdown           = 0x0089e200;   // capture/countdown on [R+0x124]
const uint32_t GfxGlobal           = 0x01715f90;   // GFX = *(void**)(base + this)
const uint32_t Site_GuiOverlay     = 0x0089fb0b;   // E8: call 0x8f6d20, the GUI/HUD overlay (reader job 5: crashes at +0x8bda8d when run twice)
const uint32_t GuiOverlay          = 0x008f6d20;
const uint32_t Site_FadeTimer      = 0x0089fb39;   // E8: call 0x88fad0, the post/fade timer, advanced by dt each call (reader job 5)
const uint32_t FadeTimer           = 0x0088fad0;
}
namespace rblk {
const uint32_t FrameDt = 0x188c;        // float in R: the frame time DrawFrame passes on to the composite and the fade timer
}
namespace snap {
const uint32_t SnapshotInGfx = 0x5e8;   // S = *(uint8_t**)(GFX + this)
const uint32_t CamWorld      = 0x54;    // 4x4: row 0 = right axis in world, row 3 = eye position (+0x84)
const uint32_t Proj          = 0x154;
const uint32_t View          = 0x194;
const uint32_t ViewProj      = 0x1d4;
const uint32_t SaveBytes     = 0x600;   // everything the copy routine 0x76bd40 writes (+0x14..+0x5bc)
}

static const int kMaxSkipSites = 8;
static const uint8_t kNop5[5] = { 0x0F, 0x1F, 0x44, 0x00, 0x00 };
static const float kDefaultIpdM = 0.064f;
static const float kMinIpdM = 0.01f, kMaxIpdM = 0.2f;   // an eye distance outside this is a bad pose read: use the default
static const uint8_t kOpCallRel32 = 0xE8;                // x64 "call rel32"
static const uint8_t kOpJmpAbs64[2] = { 0xFF, 0x25 };   // x64 "jmp [rip+0]", followed by the 8-byte target
static const unsigned kLogEveryFrames = 1800;
static const unsigned kTraceFrames = 3;        // step-by-step log of the first stereo frames (b006: the b005 hang)
static const unsigned kReloadEveryFrames = 120; // the bisect switches are re-read from mmvr.ini this often (b008)

typedef void (*DrawFrameFn)(void* R);
static DrawFrameFn g_draw_frame = NULL;
static uint8_t* g_base = NULL;

struct SkipSite { uint8_t* at; uint8_t orig[5]; };
static SkipSite g_skip[kMaxSkipSites];
static int g_nskip = 0;
// b013 (reader job 5): the GUI overlay runs in one draw only, and the first draw gets dt = 0 with the fade timer skipped,
// so per-call post-processing state advances once per frame. ini: gui_once, first_dt0 (live).
static SkipSite g_gui_site = {}, g_fade_site = {};
static int g_gui_once = 1, g_first_dt0 = 1;

static float g_world_scale = 1.0f;
static int g_swap_eyes = 0;
// Bisect switches (b006): how many DrawFrame calls per frame, and whether to skip / shift / capture.
static int g_draws = 2, g_do_skip = 1, g_do_shift = 1, g_do_capture = 1;
// head_pose=1 (b011): each eye's full pose (position relative to the recentre point + rotation) from the headset,
// applied in camera space, with its own off-axis projection. 0 = the b010 position-only shift.
static int g_head_pose = 1;
static volatile LONG g_recenter = 1;
static float g_ref_pos[3];
static volatile LONG g_took = 0;
static SRWLOCK g_view_lock = SRWLOCK_INIT;
static XrEyeView g_pending[2], g_committed[2];
static bool g_committed_valid[2] = { false, false };
static unsigned g_frames = 0;

static bool write_code(void* dst, const void* src, size_t n) {
    DWORD old;
    if (!VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(dst, src, n);
    DWORD tmp; VirtualProtect(dst, n, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
    return true;
}

// Executable memory within 2 GB below the exe, so a rel32 call can reach a jump stub there.
static uint8_t* alloc_near(uint8_t* target, size_t size) {
    SYSTEM_INFO si; GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity;
    uintptr_t lo = (uintptr_t)target > 0x70000000u ? (uintptr_t)target - 0x70000000u : gran;
    for (uintptr_t a = ((uintptr_t)target & ~(gran - 1)); a > lo; a -= gran) {
        void* p = VirtualAlloc((void*)a, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return (uint8_t*)p;
    }
    return NULL;
}

static uint8_t* call_target(uint8_t* site) {
    if (site[0] != kOpCallRel32) return NULL;
    int32_t rel; memcpy(&rel, site + 1, 4);
    return site + 5 + rel;
}

static void set_skips(bool skip) {
    for (int i = 0; i < g_nskip; i++) write_code(g_skip[i].at, skip ? kNop5 : g_skip[i].orig, 5);
}

static uint8_t* snapshot() {
    uint8_t* gfx = *(uint8_t**)(g_base + rva::GfxGlobal);
    return gfx ? *(uint8_t**)(gfx + snap::SnapshotInGfx) : NULL;
}

// Shift the snapshot's camera by e (game units, signed) along its own right axis.
//   View' = T(-d) View      ->  View'[3].x -= e          (view space x = the camera's right axis)
//   ViewProj' = View' Proj  ->  ViewProj'[3] -= e * Proj[0]
//   eye' = eye + e * right_world (CamWorld row 0)
static void shift_eye(uint8_t* S, float e) {
    float* view = (float*)(S + snap::View);
    float* proj = (float*)(S + snap::Proj);
    float* vp = (float*)(S + snap::ViewProj);
    float* cw = (float*)(S + snap::CamWorld);
    view[12] -= e;
    for (int c = 0; c < 4; c++) vp[12 + c] -= e * proj[c];
    for (int c = 0; c < 3; c++) cw[12 + c] += e * cw[c];
}

// ---- b011: full eye pose. Row vectors (p' = p M), as the game uses. The game's view space is x right, y up,
// looking down -z (measured: Proj row 2 = (0,0,0,-1)), the same axes as OpenXR, so a headset pose applies directly
// in camera-local space.
static void mat_mul(const float* a, const float* b, float* out) {
    float r[16];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j] + a[i * 4 + 3] * b[12 + j];
    memcpy(out, r, sizeof r);
}

// Eye-in-camera-space matrix: rotation from the quaternion (rows = the eye's axes), translation t.
static void eye_matrix(const float q[4], const float t[3], float* m) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float c[9] = { 1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
                   2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                   2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y) };   // column-vector form
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) m[i * 4 + j] = c[j * 3 + i]; m[i * 4 + 3] = 0; }
    m[12] = t[0]; m[13] = t[1]; m[14] = t[2]; m[15] = 1;
}

// Inverse of a rigid row-vector transform (rotation rows 0-2, translation row 3).
static void rigid_inverse(const float* m, float* out) {
    float r[16] = {};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i * 4 + j] = m[j * 4 + i];
    for (int j = 0; j < 3; j++) r[12 + j] = -(m[12] * r[j] + m[13] * r[4 + j] + m[14] * r[8 + j]);
    r[15] = 1;
    memcpy(out, r, sizeof r);
}

// Off-axis projection in the game's form (reversed infinite depth: row 3 z = near, row 2 w = -1), from the eye's FOV.
static void eye_projection(const float* game_proj, const float fov[4], float* out) {
    memcpy(out, game_proj, 64);
    float tl = tanf(fov[0]), tr = tanf(fov[1]), tu = tanf(fov[2]), td = tanf(fov[3]);
    out[0] = 2.0f / (tr - tl); out[1] = 0; out[2] = 0;
    out[4] = 0; out[5] = 2.0f / (tu - td); out[6] = 0;
    // x_ndc = sx * x / (-z) - (r + l) / (r - l), with clip w = -z  ->  x_clip = sx * x + ((r + l) / (r - l)) * z.
    // (b011 had the minus sign here: each eye's picture was pushed the wrong way, measured in the simulator.)
    out[8] = (tr + tl) / (tr - tl); out[9] = (tu + td) / (tu - td);
}

// Place S's camera at one eye: CamWorld_e = Eye_e x CamWorld, View = inverse, Proj = the eye's own, ViewProj.
static int g_eye_proj = 1;   // b014: 0 = keep the game's projection (the lighting passes rebuild positions from its FOV)
static void set_eye_pose(uint8_t* S, const XrEyeView& v) {
    float* cw = (float*)(S + snap::CamWorld);
    float t[3] = { (v.pos[0] - g_ref_pos[0]) * g_world_scale, (v.pos[1] - g_ref_pos[1]) * g_world_scale,
                   (v.pos[2] - g_ref_pos[2]) * g_world_scale };
    float e[16]; eye_matrix(v.quat, t, e);
    mat_mul(e, cw, cw);
    rigid_inverse(cw, (float*)(S + snap::View));
    if (g_eye_proj) eye_projection((const float*)(S + snap::Proj), v.fov, (float*)(S + snap::Proj));
    mat_mul((const float*)(S + snap::View), (const float*)(S + snap::Proj), (float*)(S + snap::ViewProj));
}

// The game's own projection as an OpenXR FOV (symmetric): tan(half angle) = 1 / scale.
static void game_fov(const uint8_t* S, float fov[4]) {
    const float* p = (const float*)(S + snap::Proj);
    float tx = p[0] != 0.0f ? 1.0f / fabsf(p[0]) : 1.0f, ty = p[5] != 0.0f ? 1.0f / fabsf(p[5]) : 1.0f;
    fov[0] = -atanf(tx); fov[1] = atanf(tx); fov[2] = atanf(ty); fov[3] = -atanf(ty);
}

static void capture(int eye) {
    if (g_do_capture == 2) { stereo_capture_private(eye); return; }
    ID3D11Texture2D* bb = mmvr_game_backbuffer();
    if (!bb) return;
    stereo_capture_eye(eye, bb);
    bb->Release();
}

// Replaces the draw-thread loop's call to DrawFrame(R).
static unsigned g_trace_until = kTraceFrames;   // trace again for a few frames after a switch changes
#define TRACE(...) do { if (g_frames < g_trace_until) mmvr_log(__VA_ARGS__); } while (0)

// Re-reads the bisect switches (draw thread, every kReloadEveryFrames frames: one small file read).
static void reload_switches() {
    int d = cfg_int("stereo_draws", 2) == 1 ? 1 : 2, k = cfg_int("stereo_skip", 1), sh = cfg_int("stereo_shift", 1), c = cfg_int("stereo_capture", 1);
    int hp = cfg_int("head_pose", 1), sw = cfg_int("swap_eyes", 0);   // live since b013
    int go = cfg_int("gui_once", 1), dz = cfg_int("first_dt0", 1);   // live since b013
    int ep = cfg_int("eye_proj", 1);   // live since b014
    if (d == g_draws && k == g_do_skip && sh == g_do_shift && c == g_do_capture && hp == g_head_pose && sw == g_swap_eyes &&
        go == g_gui_once && dz == g_first_dt0 && ep == g_eye_proj) return;
    g_draws = d; g_do_skip = k; g_do_shift = sh; g_do_capture = c; g_head_pose = hp; g_swap_eyes = sw; g_gui_once = go; g_first_dt0 = dz; g_eye_proj = ep;
    g_trace_until = g_frames + kTraceFrames;
    mmvr_log("stereo: switches now draws %d skip %d shift %d capture %d head_pose %d swap_eyes %d gui_once %d first_dt0 %d eye_proj %d (frame %u)",
             d, k, sh, c, hp, sw, go, dz, ep, g_frames);
}
static void dsf_wrapper(void* R) {
    XrEyeView v[2];
    uint8_t* S = snapshot();
    if (!S || !mmvr_latest_views(v)) { g_draw_frame(R); return; }
    static uint8_t saved[snap::SaveBytes];
    memcpy(saved, S, snap::SaveBytes);
    float dx = v[1].pos[0] - v[0].pos[0], dy = v[1].pos[1] - v[0].pos[1], dz = v[1].pos[2] - v[0].pos[2];
    float ipd = sqrtf(dx * dx + dy * dy + dz * dz);
    if (ipd < kMinIpdM || ipd > kMaxIpdM) ipd = kDefaultIpdM;
    float half = 0.5f * ipd * g_world_scale;
    float fov[4]; game_fov(S, fov);
    if (g_head_pose && InterlockedExchange(&g_recenter, 0)) {
        for (int c = 0; c < 3; c++) g_ref_pos[c] = 0.5f * (v[0].pos[c] + v[1].pos[c]);
        mmvr_log("stereo: recentred at head position %.3f %.3f %.3f", g_ref_pos[0], g_ref_pos[1], g_ref_pos[2]);
    }
    if (g_frames % kReloadEveryFrames == 0) reload_switches();
    if (g_head_pose)   // jitter recorder: the head pose the camera is WRITTEN with this frame (b013; b010-b012 never called it: "0.00 camera writes")
        jl_camera_q(v[0].quat[0], v[0].quat[1], v[0].quat[2], v[0].quat[3],
                    0.5f * (v[0].pos[0] + v[1].pos[0]), 0.5f * (v[0].pos[1] + v[1].pos[1]), 0.5f * (v[0].pos[2] + v[1].pos[2]));
    g_step_draw = 1;
    TRACE("stereo trace f%u: thread %lu, R %p, S %p", g_frames, GetCurrentThreadId(), R, (void*)S);
    for (int k = 0; k < g_draws; k++) {
        int eye = g_swap_eyes ? 1 - k : k;
        LONG st = 100 + (eye + 1) * 10;
        g_step_draw = st + 2;
        g_pending[eye] = v[eye];
        if (g_head_pose) {
            set_eye_pose(S, v[eye]);   // eye_proj 1: the eye's own FOV goes to OpenXR unchanged
            if (!g_eye_proj) memcpy(g_pending[eye].fov, fov, sizeof fov);   // eye_proj 0: the picture has the game's FOV
        }
        else {
            if (g_do_shift) shift_eye(S, eye == 0 ? -half : half);
            memcpy(g_pending[eye].fov, fov, sizeof fov);
        }
        bool first = (k == 0 && g_draws > 1 && g_do_skip);
        bool dt0 = (k == 0 && g_draws > 1 && g_first_dt0 && g_fade_site.at);
        bool no_gui = (k == 1 && g_gui_once && g_gui_site.at);
        float* dt = (float*)((uint8_t*)R + rblk::FrameDt);
        float dt_saved = *dt;
        if (first) set_skips(true);
        if (dt0) { *dt = 0.0f; write_code(g_fade_site.at, kNop5, 5); }
        if (no_gui) write_code(g_gui_site.at, kNop5, 5);
        TRACE("stereo trace f%u eye %d: draw (skips %d, dt0 %d, no gui %d, dt %.4f)", g_frames, eye, (int)first, (int)dt0, (int)no_gui, dt_saved);
        g_step_draw = st + 3;
        g_draw_frame(R);
        g_step_draw = st + 4;
        TRACE("stereo trace f%u eye %d: drawn", g_frames, eye);
        if (first) set_skips(false);
        if (dt0) { *dt = dt_saved; write_code(g_fade_site.at, g_fade_site.orig, 5); }
        if (no_gui) write_code(g_gui_site.at, g_gui_site.orig, 5);
        if (g_do_capture) { capture(eye); g_step_draw = st + 5; TRACE("stereo trace f%u eye %d: captured", g_frames, eye); }
        memcpy(S, saved, snap::SaveBytes);
    }
    g_step_draw = 9;
    if (g_do_capture) InterlockedExchange(&g_took, g_do_capture);
    if (++g_frames == 1 || g_frames % kLogEveryFrames == 0)
        mmvr_log("stereo: frame %u, eye distance %.4f m x scale %.2f, fov h %.1f v %.1f deg", g_frames, ipd, g_world_scale,
                 (fov[1] - fov[0]) * 57.29578f, (fov[2] - fov[3]) * 57.29578f);
}

bool stereo_install() {
    g_base = (uint8_t*)GetModuleHandleA(NULL);
    g_world_scale = cfg_float("world_scale", 1.0f);
    g_swap_eyes = cfg_int("swap_eyes", 0);
    g_draws = cfg_int("stereo_draws", 2) == 1 ? 1 : 2;
    g_do_skip = cfg_int("stereo_skip", 1);
    g_do_shift = cfg_int("stereo_shift", 1);
    g_do_capture = cfg_int("stereo_capture", 1);
    g_head_pose = cfg_int("head_pose", 1);
    uint8_t* site = g_base + rva::Site_Loop_DrawFrame;
    uint8_t* df = g_base + rva::DrawFrame;
    if (call_target(site) != df) { mmvr_log("stereo: %06x is not 'call DrawFrame' (other game build?); stereo off", rva::Site_Loop_DrawFrame); return false; }
    // The once-per-frame calls inside DrawFrame, found by their targets (not by fixed offsets).
    for (uint8_t* p = df; p < g_base + rva::DrawFrameScanEnd && g_nskip < kMaxSkipSites; p++) {
        uint8_t* t = call_target(p);
        if (t == g_base + rva::FlipA || t == g_base + rva::FlipB || t == g_base + rva::Countdown) {
            g_skip[g_nskip].at = p; memcpy(g_skip[g_nskip].orig, p, 5); g_nskip++;
            mmvr_log("stereo: once-per-frame call at %06llx -> %06llx (skipped for the first eye)",
                     (unsigned long long)(p - g_base), (unsigned long long)(t - g_base));
        }
    }
    // b013: the GUI overlay and fade timer call sites, checked by their targets (another game build: the switch stays off).
    struct { uint32_t site, target; SkipSite* out; const char* name; } b14[2] = {
        { rva::Site_GuiOverlay, rva::GuiOverlay, &g_gui_site, "GUI overlay" },
        { rva::Site_FadeTimer, rva::FadeTimer, &g_fade_site, "fade timer" } };
    for (auto& b : b14) {
        uint8_t* p = g_base + b.site;
        if (call_target(p) == g_base + b.target) { b.out->at = p; memcpy(b.out->orig, p, 5); mmvr_log("stereo: %s call at %06x found", b.name, b.site); }
        else mmvr_log("stereo: %06x is not the %s call; that switch stays off", b.site, b.name);
    }
    g_gui_once = cfg_int("gui_once", 1); g_first_dt0 = cfg_int("first_dt0", 1); g_eye_proj = cfg_int("eye_proj", 1);
    if (g_nskip < 3) { mmvr_log("stereo: found %d of the 3 once-per-frame calls; stereo off", g_nskip); return false; }
    g_draw_frame = (DrawFrameFn)df;
    uint8_t* stub = alloc_near(site, 64);
    if (!stub) { mmvr_log("stereo: no memory near the exe for the jump stub; stereo off"); return false; }
    uint64_t abs = (uint64_t)(uintptr_t)&dsf_wrapper;   // FF 25 00000000 <abs64> : jmp [rip+0]
    stub[0] = kOpJmpAbs64[0]; stub[1] = kOpJmpAbs64[1]; memset(stub + 2, 0, 4); memcpy(stub + 6, &abs, 8);
    FlushInstructionCache(GetCurrentProcess(), stub, 14);
    int32_t nrel = (int32_t)(stub - (site + 5));
    uint8_t call[5] = { kOpCallRel32 }; memcpy(call + 1, &nrel, 4);
    if (!write_code(site, call, 5)) { mmvr_log("stereo: VirtualProtect failed on the call site"); return false; }
    mmvr_log("stereo: installed (%d once-per-frame calls found, world_scale %.2f, swap_eyes %d; draws %d skip %d shift %d capture %d head_pose %d)",
             g_nskip, g_world_scale, g_swap_eyes, g_draws, g_do_skip, g_do_shift, g_do_capture, g_head_pose);
    return true;
}

// Inside stereo_capture_eye (mmvr_frame.cpp), after the copy, under that eye's keyed mutex.
void stereo_capture_commit(int eye) {
    if (eye != 0 && eye != 1) return;
    AcquireSRWLockExclusive(&g_view_lock);
    g_committed[eye] = g_pending[eye];
    g_committed_valid[eye] = true;
    ReleaseSRWLockExclusive(&g_view_lock);
}

bool stereo_views_for_submit(XrEyeView out[2]) {
    AcquireSRWLockShared(&g_view_lock);
    bool ok = g_committed_valid[0] && g_committed_valid[1];
    if (ok) { out[0] = g_committed[0]; out[1] = g_committed[1]; }
    ReleaseSRWLockShared(&g_view_lock);
    return ok;
}

int stereo_took_frame() { return (int)InterlockedExchange(&g_took, 0); }
void stereo_recenter() { InterlockedExchange(&g_recenter, 1); }
