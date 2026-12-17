/**
 * @file        rex/input/ps4/ps4_input_driver.h
 * @brief       Input driver for PS4 controllers (DualShock 4) through scePad
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include <rex/input/input_driver.h>

namespace rex::input::ps4 {

// One slot per signed-in PS4 user (at most 4): on the PS4 a controller belongs to a user, and scePadOpen takes the
// user's id. Users who sign in or out while the game runs are picked up on the next poll.
class PS4InputDriver final : public InputDriver {
 public:
  static constexpr size_t kSlotCount = 4;

  explicit PS4InputDriver(rex::ui::Window* window, size_t window_z_order);
  ~PS4InputDriver() override;

  X_STATUS Setup() override;

  void EnumerateDevices(std::vector<DeviceInfo>& out) override;
  X_RESULT GetDeviceState(DeviceId id, X_INPUT_STATE* out_state) override;
  X_RESULT GetDeviceCapabilities(DeviceId id, uint32_t flags, X_INPUT_CAPABILITIES* out_caps) override;
  X_RESULT SetDeviceVibration(DeviceId id, X_INPUT_VIBRATION* vibration) override;
  X_RESULT GetDeviceKeystroke(DeviceId id, uint32_t flags, X_INPUT_KEYSTROKE* out_keystroke) override;

 private:
  struct Slot;

  Slot* FindSlot(DeviceId id);
  void RefreshUsers();
  void Poll(Slot& slot);

  std::mutex mutex_;
  std::array<std::unique_ptr<Slot>, kSlotCount> slots_;
  uint64_t next_device_id_ = 1;
  uint64_t last_user_refresh_ms_ = 0;
  bool initialized_ = false;
};

}  // namespace rex::input::ps4
