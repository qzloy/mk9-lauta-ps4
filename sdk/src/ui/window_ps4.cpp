/**
 * @file        ui/window_ps4.cpp
 * @brief       Window for PS4: the single fullscreen VideoOut port (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include <rex/ui/window_ps4.h>

#include <rex/logging.h>
#include <rex/ui/surface_ps4.h>
#include <rex/ui/windowed_app_context_ps4.h>

namespace rex::ui {

std::unique_ptr<Window> Window::Create(WindowedAppContext& app_context, const std::string_view title,
                                       uint32_t desired_logical_width, uint32_t desired_logical_height) {
  return std::make_unique<WindowPS4>(app_context, title, desired_logical_width, desired_logical_height);
}

WindowPS4::WindowPS4(WindowedAppContext& app_context, const std::string_view title,
                     uint32_t desired_logical_width, uint32_t desired_logical_height)
    : Window(app_context, title, desired_logical_width, desired_logical_height) {}

WindowPS4::~WindowPS4() {
  EnterDestructor();
  ps4_app_context().UnregisterWindow(this);
}

PS4WindowedAppContext& WindowPS4::ps4_app_context() const {
  return static_cast<PS4WindowedAppContext&>(app_context());
}

bool WindowPS4::OpenImpl() {
  // One screen, owned by the application: the desired size is ignored. VideoOut buffers are always 1920x1080; the
  // system scales them for a 720p TV and the PS4 Pro upscales them for 4K.
  ps4_app_context().RegisterWindow(this);
  REXLOG_INFO("WindowPS4: VideoOut {}x{}", PS4VideoOutSurface::kWidth, PS4VideoOutSurface::kHeight);
  WindowDestructionReceiver destruction_receiver(this);
  OnActualSizeUpdate(PS4VideoOutSurface::kWidth, PS4VideoOutSurface::kHeight, destruction_receiver);
  if (destruction_receiver.IsWindowDestroyed()) {
    return true;
  }
  OnFocusUpdate(true, destruction_receiver);
  return true;
}

void WindowPS4::RequestCloseImpl() {
  PerformClose();
}

void WindowPS4::PerformClose() {
  WindowDestructionReceiver destruction_receiver(this);
  OnBeforeClose(destruction_receiver);
  if (destruction_receiver.IsWindowDestroyed()) {
    return;
  }
  ps4_app_context().UnregisterWindow(this);
  OnAfterClose();
}

std::unique_ptr<Surface> WindowPS4::CreateSurfaceImpl(Surface::TypeFlags allowed_types) {
  if (!(allowed_types & Surface::kTypeFlag_PS4VideoOut)) {
    return nullptr;
  }
  return std::make_unique<PS4VideoOutSurface>();
}

void WindowPS4::RequestPaintImpl() {
  // Coalesce: at most one pending paint at a time.
  if (paint_pending_.exchange(true, std::memory_order_acq_rel)) {
    return;
  }
  ps4_app_context().WakeUILoop();
}

void WindowPS4::HandlePendingPaint() {
  if (!paint_pending_.exchange(false, std::memory_order_acq_rel)) {
    return;
  }
  OnPaint();
}

void WindowPS4::HandleCloseRequest() {
  WindowDestructionReceiver destruction_receiver(this);
  if (SendCloseRequestToListeners(destruction_receiver) && !destruction_receiver.IsWindowDestroyed()) {
    PerformClose();
  }
}

}  // namespace rex::ui
