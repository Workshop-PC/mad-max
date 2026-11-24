// mmvr: Mad Max VR mod. Shared declarations.
// Lives inside our dxgi.dll proxy (gen/ is proxy-gen output; build.sh patches it to call mmvr_on_attach).
#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

// ---- log + config (mmvr_main.cpp) ----
void mmvr_log(const char* fmt, ...);
const char* mmvr_dir();                       // <game folder>\mmvr (no trailing slash)
int   cfg_int(const char* key, int def);
float cfg_float(const char* key, float def);
void  cfg_str(const char* key, const char* def, char* out, int n);

// ---- dxgi side (mmvr_dxgi.cpp) ----
// Called from Present (render thread), before the real Present.
void mmvr_on_present(IDXGISwapChain* sc);
ID3D11Texture2D* mmvr_game_backbuffer();   // the game's current back buffer (AddRef'd), or NULL


// ---- OpenXR (mmvr_xr.cpp) ----
struct XrEyeView {           // one eye, as located for the frame being drawn
    float pos[3];            // metres, OpenXR space (+x right, +y up, -z forward)
    float quat[4];           // x y z w
    float fov[4];            // angleLeft, angleRight, angleUp, angleDown (radians)
};
// Makes the session on a D3D11 device of its own (returned in out_dev), on the runtime's adapter.
bool  xr_start(ID3D11Device** out_dev, int eye_w, int eye_h, DXGI_FORMAT fmt);
bool  xr_running();
// Begins an OpenXR frame and returns the two eye views for it. False = do not render VR this frame.
bool  xr_begin_frame(XrEyeView out[2]);
// Copies one finished eye picture into that eye's swapchain image (same size and format family).
void  xr_submit_eye(int eye, ID3D11DeviceContext* ctx, ID3D11Texture2D* src);
// Ends the frame (projection layer with both eyes). Safe to call when begin returned false.
void  xr_end_frame();
void  xr_shutdown();
// The pose and FOV this frame's picture for that eye was rendered with (stereo); default: the located view.
void  xr_set_submit_view(int eye, const XrEyeView& v);
// The newest pair of eye views the XR thread located (mmvr_frame.cpp). False until the first one.
bool  mmvr_latest_views(XrEyeView out[2]);

// ---- probe (mmvr_probe.cpp, b003): who fills the constant buffers; probe=1 in mmvr.ini ----
void probe_on_present(ID3D11Device* dev);   // render thread, every game Present

// ---- true stereo (mmvr_stereo.cpp) ----
bool stereo_install();                            // at attach: eye patch, camera hook, per-eye RenderCameraView
void stereo_capture_commit(int eye);              // inside stereo_capture_eye, after the copy, under the mutex
bool stereo_views_for_submit(XrEyeView out[2]);   // XR thread: views of the newest committed eye pictures
int  stereo_took_frame();                         // at Present: 0 = not stereo, 1 = eyes captured, 2 = eyes in the private textures
bool stereo_capture_private(int eye);             // mmvr_frame.cpp, draw thread: capture mode 2
void stereo_recenter();
void stereo_capture_eye(int eye, ID3D11Texture2D* src);   // mmvr_frame.cpp: render thread, game context
