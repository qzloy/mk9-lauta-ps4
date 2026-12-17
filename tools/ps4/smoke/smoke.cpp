/**
 * @file        tools/ps4/smoke/smoke.cpp
 * @brief       PS4 smoke test of the ReXGlue SDK, without the game (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * An ImGui window on VideoOut (the SDK's Vulkan presenter on Crema's RADV), the first DualShock 4's state read through
 * the SDK's PS4 input driver, and a quiet 440 Hz tone on sceAudioOut while Cross is held. OPTIONS + touch pad quits.
 * Log: /data/rexglue (the SDK's default log folder for the platform) and the console's klog.
 */

#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

#include <imgui.h>

#include <rex/platform/ps4_trace.h>
#include <rex/input/input.h>
#include <rex/input/ps4/ps4_input_driver.h>
#include <rex/logging.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/presenter.h>
#include <rex/ui/vulkan/provider.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>
#include <rex/ui/windowed_app.h>

#include <orbis/AudioOut.h>

namespace {

using namespace rex;
using namespace rex::input;

std::atomic<bool> g_tone{false};
std::atomic<bool> g_audio_running{true};

void AudioThread() {
  constexpr uint32_t kSamples = 256;
  const int32_t init = sceAudioOutInit();  // again after PS4AudioSystem's is harmless (already initialized)
  REX_PS4_TRACE("smoke: sceAudioOutInit -> 0x%x", unsigned(init));
  const int32_t port = sceAudioOutOpen(0xFF, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, kSamples, 48000,
                                       ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
  if (port < 0) {
    REXLOG_ERROR("smoke: sceAudioOutOpen failed: 0x{:08X}", uint32_t(port));
    return;
  }
  REXLOG_INFO("smoke: audio port {}", port);
  REX_PS4_TRACE("smoke: audio port %d", port);
  alignas(64) int16_t buffers[2][kSamples * 2];
  double phase = 0.0;
  int which = 0;
  while (g_audio_running.load(std::memory_order_relaxed)) {
    int16_t* out = buffers[which];
    which ^= 1;
    const bool on = g_tone.load(std::memory_order_relaxed);
    for (uint32_t i = 0; i < kSamples; ++i) {
      const int16_t v = on ? int16_t(std::sin(phase) * 3000.0) : 0;
      phase += 2.0 * 3.14159265358979 * 440.0 / 48000.0;
      out[i * 2] = v;
      out[i * 2 + 1] = v;
    }
    sceAudioOutOutput(port, out);
  }
  sceAudioOutOutput(port, nullptr);
  sceAudioOutClose(port);
}

class SmokeDialog final : public ui::ImGuiDialog {
 public:
  SmokeDialog(ui::ImGuiDrawer* drawer, ui::Presenter* presenter, input::ps4::PS4InputDriver* pad,
              std::function<void()> quit)
      : ImGuiDialog(drawer), presenter_(presenter), pad_(pad), quit_(std::move(quit)) {}

 protected:
  void OnDraw(ImGuiIO& io) override {
    ++frames_;
    ImGui::SetNextWindowPos(ImVec2(100, 100), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(900, 520), ImGuiCond_Always);
    ImGui::Begin("ReXGlue PS4 smoke test", nullptr, ImGuiWindowFlags_NoCollapse);
    ImGui::Text("VideoOut + RADV: frame %llu, %.1f fps", (unsigned long long)frames_, io.Framerate);

    X_INPUT_STATE state{};
    bool have_pad = false;
    if (pad_) {
      std::vector<input::DeviceInfo> devices;
      pad_->EnumerateDevices(devices);
      if (!devices.empty()) {
        have_pad = pad_->GetDeviceState(devices[0].id, &state) == X_ERROR_SUCCESS;
        ImGui::Text("Pads: %zu (%s)", devices.size(), devices[0].guid.c_str());
      } else {
        ImGui::Text("Pads: none");
      }
    }
    if (have_pad) {
      const auto& g = state.gamepad;
      const uint16_t b = uint16_t(g.buttons);
      ImGui::Text("Buttons 0x%04X  LT %3u  RT %3u", b, unsigned(uint8_t(g.left_trigger)),
                  unsigned(uint8_t(g.right_trigger)));
      ImGui::Text("Left stick  %6d %6d", int(int16_t(g.thumb_lx)), int(int16_t(g.thumb_ly)));
      ImGui::Text("Right stick %6d %6d", int(int16_t(g.thumb_rx)), int(int16_t(g.thumb_ry)));
      g_tone = (b & X_INPUT_GAMEPAD_A) != 0;
      if ((b & X_INPUT_GAMEPAD_START) && (b & X_INPUT_GAMEPAD_BACK) && quit_) {
        auto quit = std::move(quit_);
        quit_ = nullptr;
        quit();
      }
    }
    ImGui::Separator();
    ImGui::TextWrapped("Hold Cross for a 440 Hz tone (sceAudioOut). OPTIONS + touch pad click quits.");
    ImGui::End();
    // Paint continuously.
    presenter_->RequestUIPaintFromUIThread();
  }

 private:
  ui::Presenter* presenter_;
  input::ps4::PS4InputDriver* pad_;
  std::function<void()> quit_;
  uint64_t frames_ = 0;
};

class SmokeApp final : public ui::WindowedApp, public ui::WindowListener {
 public:
  static std::unique_ptr<ui::WindowedApp> Create(ui::WindowedAppContext& app_context) {
    return std::unique_ptr<ui::WindowedApp>(new SmokeApp(app_context));
  }

  bool OnInitialize() override {
    REXLOG_INFO("smoke: start");
    REX_PS4_TRACE("smoke: Vulkan provider");
    provider_ = ui::vulkan::VulkanProvider::Create(/*with_gpu_emulation=*/false, /*with_presentation=*/true);
    if (!provider_) {
      REXLOG_ERROR("smoke: no Vulkan provider (RADV)");
      return false;
    }
    REX_PS4_TRACE("smoke: presenter");
    presenter_ = provider_->CreatePresenter();
    REX_PS4_TRACE("smoke: immediate drawer");
    immediate_drawer_ = provider_->CreateImmediateDrawer();
    if (!presenter_ || !immediate_drawer_) {
      REXLOG_ERROR("smoke: no presenter or immediate drawer");
      return false;
    }
    immediate_drawer_->SetPresenter(presenter_.get());

    REX_PS4_TRACE("smoke: window");
    window_ = ui::Window::Create(app_context(), "rexps4smoke", 1920, 1080);
    window_->AddListener(this);
    window_->Open();
    REX_PS4_TRACE("smoke: window presenter");
    window_->SetPresenter(presenter_.get());

    REX_PS4_TRACE("smoke: pad");
    pad_ = std::make_unique<input::ps4::PS4InputDriver>(window_.get(), 0);
    if (pad_->Setup() != X_STATUS_SUCCESS) {
      REXLOG_ERROR("smoke: pad setup failed");
      pad_.reset();
    }

    REX_PS4_TRACE("smoke: ImGui");
    imgui_drawer_ = std::make_unique<ui::ImGuiDrawer>(window_.get(), 64);
    imgui_drawer_->SetPresenterAndImmediateDrawer(presenter_.get(), immediate_drawer_.get());
    dialog_ = std::make_unique<SmokeDialog>(imgui_drawer_.get(), presenter_.get(), pad_.get(),
                                            [this] { app_context().QuitFromUIThread(); });
    REX_PS4_TRACE("smoke: audio thread");
    audio_ = std::thread(AudioThread);
    REX_PS4_TRACE("smoke: ready");
    return true;
  }

  void OnDestroy() override {
    g_audio_running = false;
    if (audio_.joinable()) audio_.join();
    dialog_.reset();
    if (imgui_drawer_) imgui_drawer_->SetPresenterAndImmediateDrawer(nullptr, nullptr);
    imgui_drawer_.reset();
    if (window_) window_->SetPresenter(nullptr);
    if (immediate_drawer_) immediate_drawer_->SetPresenter(nullptr);
    immediate_drawer_.reset();
    presenter_.reset();
    window_.reset();
    provider_.reset();
  }

  void OnClosing(ui::UIEvent& e) override {
    (void)e;
    app_context().QuitFromUIThread();
  }

 private:
  explicit SmokeApp(ui::WindowedAppContext& app_context) : WindowedApp(app_context, "rexps4smoke") {}

  std::unique_ptr<ui::vulkan::VulkanProvider> provider_;
  std::unique_ptr<ui::Presenter> presenter_;
  std::unique_ptr<ui::ImmediateDrawer> immediate_drawer_;
  std::unique_ptr<ui::Window> window_;
  std::unique_ptr<input::ps4::PS4InputDriver> pad_;
  std::unique_ptr<ui::ImGuiDrawer> imgui_drawer_;
  std::unique_ptr<SmokeDialog> dialog_;
  std::thread audio_;
};

}  // namespace

REX_DEFINE_APP(rexps4smoke, SmokeApp::Create)
