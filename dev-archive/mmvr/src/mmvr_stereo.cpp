// mmvr_stereo.cpp: true stereo for Mad Max (Apex engine). STUB in build b002: the VR pipe only (the game's flat
// picture goes to both eyes from mmvr_frame.cpp). The real version renders each eye on its own every frame; how
// depends on the render-path findings in engine-research/ENGINE-DOSSIER.md.
#include "mmvr.h"

bool stereo_install() { mmvr_log("stereo: not built yet (b002 is the VR pipe only)"); return false; }
void stereo_capture_commit(int) {}
bool stereo_views_for_submit(XrEyeView*) { return false; }
bool stereo_took_frame() { return false; }
void stereo_recenter() {}
