/**
 * @file        rex/ui/window_ps4.h
 * @brief       Window for PS4: the single fullscreen VideoOut port
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <atomic>
#include <memory>
#include <string_view>

#include <rex/ui/window.h>

namespace rex::ui {

class PS4WindowedAppContext;

// The PS4 has no windowing system: there is one 1920x1080 VideoOut port, which
// the Vulkan WSI shim (vulkan/ps4_vk_wsi.cpp) presents to.
class WindowPS4 final : public Window {
 public:
  WindowPS4(WindowedAppContext& app_context, const std::string_view title,
            uint32_t desired_logical_width, uint32_t desired_logical_height);
  ~WindowPS4() override;

  void HandlePendingPaint();
  void HandleCloseRequest();

 protected:
  bool OpenImpl() override;
  void RequestCloseImpl() override;

  std::unique_ptr<Surface> CreateSurfaceImpl(Surface::TypeFlags allowed_types) override;
  void RequestPaintImpl() override;

 private:
  PS4WindowedAppContext& ps4_app_context() const;
  void PerformClose();

  std::atomic<bool> paint_pending_{false};
};

}  // namespace rex::ui
