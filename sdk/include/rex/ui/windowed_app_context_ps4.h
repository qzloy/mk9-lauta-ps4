/**
 * @file        rex/ui/windowed_app_context_ps4.h
 * @brief       UI loop for PS4
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <condition_variable>
#include <mutex>
#include <vector>

#include <rex/ui/windowed_app_context.h>

namespace rex::ui {

class WindowPS4;

class PS4WindowedAppContext final : public WindowedAppContext {
 public:
  PS4WindowedAppContext();
  ~PS4WindowedAppContext() override;

  bool Initialize();

  void NotifyUILoopOfPendingFunctions() override;
  void PlatformQuitFromUIThread() override;

  int RunMainMessageLoop();

  void WakeUILoop() { NotifyUILoopOfPendingFunctions(); }

  void RegisterWindow(WindowPS4* window);
  void UnregisterWindow(WindowPS4* window);

 private:
  bool IsRegistered(const WindowPS4* window) const;

  std::mutex wake_mutex_;
  std::condition_variable wake_cv_;
  bool wake_pending_ = false;
  std::vector<WindowPS4*> windows_;
  bool quit_requested_ = false;
};

}  // namespace rex::ui
