/**
 * @file        ui/windowed_app_context_ps4.cpp
 * @brief       UI loop for PS4 (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * There are no window or applet events to wait for: the system suspends the whole process for the home screen and
 * kills it when the user closes the application. The loop only runs posted functions and pending paints, and wakes
 * up at least every 100 ms.
 */

#include <rex/ui/windowed_app_context_ps4.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>

#include <rex/logging.h>
#include <rex/ui/window_ps4.h>

namespace rex::ui {

PS4WindowedAppContext::PS4WindowedAppContext() = default;

PS4WindowedAppContext::~PS4WindowedAppContext() {
  // Execute leftover pending functions before the loop machinery goes away, mirroring the shutdown contract
  // documented in WindowedAppContext.
  ExecutePendingFunctionsFromUIThread();
}

bool PS4WindowedAppContext::Initialize() {
  return true;
}

void PS4WindowedAppContext::NotifyUILoopOfPendingFunctions() {
  {
    std::lock_guard<std::mutex> lock(wake_mutex_);
    wake_pending_ = true;
  }
  wake_cv_.notify_one();
}

void PS4WindowedAppContext::PlatformQuitFromUIThread() {
  // RunMainMessageLoop re-checks HasQuitFromUIThread after every wakeup.
  NotifyUILoopOfPendingFunctions();
}

void PS4WindowedAppContext::RegisterWindow(WindowPS4* window) {
  if (!IsRegistered(window)) {
    windows_.push_back(window);
  }
}

void PS4WindowedAppContext::UnregisterWindow(WindowPS4* window) {
  windows_.erase(std::remove(windows_.begin(), windows_.end(), window), windows_.end());
  if (windows_.empty() && !quit_requested_) {
    quit_requested_ = true;
  }
}

bool PS4WindowedAppContext::IsRegistered(const WindowPS4* window) const {
  return std::find(windows_.begin(), windows_.end(), window) != windows_.end();
}

int PS4WindowedAppContext::RunMainMessageLoop() {
  while (!HasQuitFromUIThread()) {
    {
      std::unique_lock<std::mutex> lock(wake_mutex_);
      wake_cv_.wait_for(lock, std::chrono::milliseconds(100), [this] { return wake_pending_; });
      wake_pending_ = false;
    }
    ExecutePendingFunctionsFromUIThread();
    if (HasQuitFromUIThread()) {
      break;
    }
    const std::vector<WindowPS4*> windows = windows_;
    for (WindowPS4* window : windows) {
      if (IsRegistered(window)) {
        window->HandlePendingPaint();
      }
    }
    if (quit_requested_ && windows_.empty()) {
      QuitFromUIThread();
    }
  }
  return EXIT_SUCCESS;
}

}  // namespace rex::ui
