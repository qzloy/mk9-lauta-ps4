// mk9-lauta (2026-12-17): PS4 stand-ins for the PC-only layers the PS4 build leaves out (app/CMakeLists.txt): SDL's
// windows and keyboard (the installer, the options screen, the touch controls, the PC's controls), Renut's overlay
// screens and frame pacing (the PS4 presents through the SDK's emulated Xenos GPU for now), online play and the
// updater. Each does nothing, or answers as the PC build does with the feature off.

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/input/input_driver.h>
#include <rex/input/input_system.h>

#include "first_run_ui.h"
#include "mk9_brand.h"
#include "mk9_controls.h"
#include "mk9_frame_data.h"
#include "mk9_input_display.h"
#include "mk9_overlay_input.h"
#include "mk9_practice_record.h"
#include "mk9_renderer_start.h"
#include "mk9_touch.h"
#include "mk9_updater.h"
#include "online/curl_http.h"
#include "online/netplay.h"
#include "online/online_ui.h"
#include "options_ui.h"
#include "renut_engine/gpu/backend/render_thread.h"
#include "renut_engine/gpu/sa2_renut_pacing.h"

// Settings other code reads by name (online/netplay.cpp, renut_engine/gpu/backend/backend.cpp on the PC).
REXCVAR_DEFINE_STRING(mk9_net_room, "", "MK9 Online", "The lobby room whose session this is (empty: none)");
REXCVAR_DEFINE_INT32(mk9_net_host, 0, "MK9 Online", "Host a two-player session on this UDP port (0 = off)");
REXCVAR_DEFINE_STRING(mk9_net_join, "", "MK9 Online", "Join a two-player session at host:port");
REXCVAR_DEFINE_STRING(mk9_net_replay, "", "MK9 Online", "Replay a recorded session (not on the PS4)");
REXCVAR_DEFINE_STRING(renut_gpu_adapter, "", "Nuts&Bolts/Graphics", "GPU adapter (not on the PS4)");

namespace mk9::brand {
void Install() {}
}  // namespace mk9::brand

namespace mk9::controls {
std::unique_ptr<rex::input::DeviceAssignment> CreateAssignment() { return nullptr; }
void FindMappingsFile() {}
void AttachWindow(rex::ui::Window*) {}
}  // namespace mk9::controls

namespace mk9::first_run_ui {
void Install() {}
}  // namespace mk9::first_run_ui

namespace mk9::frame_data {
void OnFrame(uint8_t*) {}
void Install() {}
}  // namespace mk9::frame_data

namespace mk9::input_display {
void Install() {}
void NoteBlock(uint8_t*, uint32_t, uint32_t, uint32_t, uint32_t) {}
}  // namespace mk9::input_display

namespace mk9::overlay_input {
void OnFrame() {}
}  // namespace mk9::overlay_input

namespace mk9::practice_record {
void OnFrame(uint8_t*) {}
void OnPadBlock(uint8_t*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {}
void Install() {}
}  // namespace mk9::practice_record

namespace mk9::renderer_start {
void Install() {}
}  // namespace mk9::renderer_start

namespace mk9::touch {
std::unique_ptr<rex::input::InputDriver> CreateDriver() { return nullptr; }
void Install() {}
}  // namespace mk9::touch

namespace mk9::updater {
void Install() {}
}  // namespace mk9::updater

namespace mk9::options_ui {
void Install() {}
const std::vector<std::pair<const char*, const char*>>* PresetValues(const std::string&) { return nullptr; }
bool SaveToConfig(const std::vector<std::pair<std::string, std::string>>&) { return false; }
}  // namespace mk9::options_ui

namespace mk9::online_ui {
void Install() {}
void Show() {}
}  // namespace mk9::online_ui

namespace mk9::net {
HttpResult HttpGetText(const std::string&, const HttpOptions&, std::string*, size_t) {
  HttpResult result;
  result.kind = "other";
  result.text = "no network downloads on the PS4 build";
  return result;
}
}  // namespace mk9::net

// No online play on the PS4: never in a session.
namespace mk9::netplay {
bool Active() { return false; }
bool SessionGame() { return false; }
bool MovieWaitAgreed() { return false; }
int LocalPlayer() { return 0; }
int GameState() { return -1; }
void OnFrame(PPCContext&, uint8_t*, uint64_t) {}
bool ConfirmFrame(const char*) { return true; }
bool AboutToLoad(const char*) { return true; }
void Barrier(uint8_t*, const char*) {}
void OnCheck(uint32_t, uint32_t) {}
bool TakeSessionSeed(uint32_t*) { return false; }
uint32_t Busy(BusyFlag, uint32_t local) { return local; }
uint32_t Ready(ReadyFlag, uint32_t local) { return local; }
int64_t FrameRunning(uint32_t*, bool*) { return -1; }
void OverrideBlock(uint8_t*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {}
}  // namespace mk9::netplay

// Renut's frame pacing and render thread (renut_engine, not built on the PS4).
namespace sa2::renut {
void SetFrameHidden(bool) {}
bool FrameHidden() { return false; }
bool LastSwapShown() { return true; }
std::vector<std::pair<uint32_t, uint32_t>> GpuProgressRanges() { return {}; }
}  // namespace sa2::renut

namespace renut::gpu::render_thread {
void HoldGateOpen(bool) {}
void Drain() {}
}  // namespace renut::gpu::render_thread
