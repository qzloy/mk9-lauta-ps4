/**
 * @file        input/ps4/ps4_input_driver.cpp
 * @brief       Input driver for PS4 controllers (DualShock 4) through scePad (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * Buttons by position, as on an Xbox 360 pad: Cross = A, Circle = B, Square = X, Triangle = Y; L1/R1 = bumpers,
 * L2/R2 = analog triggers, OPTIONS = Start, the touch pad click = Back. The keystroke logic (menus that read
 * XInputGetKeystroke) is the Switch driver's, which is the SDL driver's.
 */

#include <rex/input/ps4/ps4_input_driver.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <string>
#include <tuple>

#include <rex/chrono/clock.h>
#include <rex/logging.h>
#include <rex/ui/virtual_key.h>

#include <orbis/Pad.h>
#include <orbis/UserService.h>

namespace rex::input::ps4 {

namespace {

constexpr int16_t kThumbThreshold = 0x4E00;
constexpr uint8_t kTriggerThreshold = 0x1F;
constexpr uint32_t kRepeatDelayMs = 400;
constexpr uint32_t kRepeatRateMs = 100;
constexpr uint64_t kUserRefreshIntervalMs = 500;
constexpr int32_t kInvalidUserId = -1;

// Same table and order as the SDL and Switch drivers.
constexpr std::array<rex::ui::VirtualKey, 34> kVkLookup = {
    rex::ui::VirtualKey::kXInputPadDpadUp,
    rex::ui::VirtualKey::kXInputPadDpadDown,
    rex::ui::VirtualKey::kXInputPadDpadLeft,
    rex::ui::VirtualKey::kXInputPadDpadRight,
    rex::ui::VirtualKey::kXInputPadStart,
    rex::ui::VirtualKey::kXInputPadBack,
    rex::ui::VirtualKey::kXInputPadLThumbPress,
    rex::ui::VirtualKey::kXInputPadRThumbPress,
    rex::ui::VirtualKey::kXInputPadLShoulder,
    rex::ui::VirtualKey::kXInputPadRShoulder,
    rex::ui::VirtualKey::kNone, /* Guide has no VK */
    rex::ui::VirtualKey::kNone, /* Unknown */
    rex::ui::VirtualKey::kXInputPadA,
    rex::ui::VirtualKey::kXInputPadB,
    rex::ui::VirtualKey::kXInputPadX,
    rex::ui::VirtualKey::kXInputPadY,
    rex::ui::VirtualKey::kXInputPadLTrigger,
    rex::ui::VirtualKey::kXInputPadRTrigger,
    rex::ui::VirtualKey::kXInputPadLThumbUp,
    rex::ui::VirtualKey::kXInputPadLThumbDown,
    rex::ui::VirtualKey::kXInputPadLThumbRight,
    rex::ui::VirtualKey::kXInputPadLThumbLeft,
    rex::ui::VirtualKey::kXInputPadLThumbUpLeft,
    rex::ui::VirtualKey::kXInputPadLThumbUpRight,
    rex::ui::VirtualKey::kXInputPadLThumbDownRight,
    rex::ui::VirtualKey::kXInputPadLThumbDownLeft,
    rex::ui::VirtualKey::kXInputPadRThumbUp,
    rex::ui::VirtualKey::kXInputPadRThumbDown,
    rex::ui::VirtualKey::kXInputPadRThumbRight,
    rex::ui::VirtualKey::kXInputPadRThumbLeft,
    rex::ui::VirtualKey::kXInputPadRThumbUpLeft,
    rex::ui::VirtualKey::kXInputPadRThumbUpRight,
    rex::ui::VirtualKey::kXInputPadRThumbDownRight,
    rex::ui::VirtualKey::kXInputPadRThumbDownLeft,
};

enum class RepeatState { kIdle, kWaiting, kRepeating };

uint64_t AnalogToKeyfield(const X_INPUT_GAMEPAD& gamepad) {
  uint64_t f = 0;
  f |= static_cast<uint64_t>(gamepad.left_trigger > kTriggerThreshold) << 16;
  f |= static_cast<uint64_t>(gamepad.right_trigger > kTriggerThreshold) << 17;
  auto thumb_x = static_cast<int16_t>(gamepad.thumb_lx);
  auto thumb_y = static_cast<int16_t>(gamepad.thumb_ly);
  for (size_t i = 0; i <= 8; i = i + 8) {
    uint64_t u = thumb_y > kThumbThreshold;
    uint64_t d = thumb_y < ~kThumbThreshold;
    uint64_t r = thumb_x > kThumbThreshold;
    uint64_t l = thumb_x < ~kThumbThreshold;
    if (u && l) {
      u = l = 0;
      f |= uint64_t(1) << (22 + i);
    }
    if (u && r) {
      u = r = 0;
      f |= uint64_t(1) << (23 + i);
    }
    if (d && r) {
      d = r = 0;
      f |= uint64_t(1) << (24 + i);
    }
    if (d && l) {
      d = l = 0;
      f |= uint64_t(1) << (25 + i);
    }
    f |= u << (18 + i);
    f |= d << (19 + i);
    f |= r << (20 + i);
    f |= l << (21 + i);
    thumb_x = static_cast<int16_t>(gamepad.thumb_rx);
    thumb_y = static_cast<int16_t>(gamepad.thumb_ry);
  }
  return f;
}

// DS4 sticks are 0..255 with 128 at rest and Y growing downwards; XInput is -32768..32767 with Y up.
int16_t StickAxis(uint8_t value, bool invert) {
  int32_t centered = int32_t(value) - 128;
  if (invert) {
    centered = -centered - 1;
  }
  const int32_t scaled = centered >= 0 ? (centered * 32767) / 127 : centered * 256;
  return int16_t(std::clamp<int32_t>(scaled, INT16_MIN, INT16_MAX));
}

uint64_t NowMs() {
  using namespace std::chrono;
  return uint64_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

}  // namespace

struct PS4InputDriver::Slot {
  int32_t user_id = kInvalidUserId;
  int32_t handle = -1;
  DeviceId id = DeviceId::kInvalid;
  bool connected = false;
  bool state_changed = true;
  bool is_active = true;
  X_INPUT_STATE state{};
  uint64_t key_buttons = 0;
  RepeatState repeat_state = RepeatState::kIdle;
  uint8_t repeat_index = 0;
  uint32_t repeat_time = 0;
};

PS4InputDriver::PS4InputDriver(rex::ui::Window* window, size_t window_z_order)
    : InputDriver(window, window_z_order) {
  for (auto& slot : slots_) {
    slot = std::make_unique<Slot>();
  }
}

PS4InputDriver::~PS4InputDriver() {
  for (auto& slot : slots_) {
    if (slot && slot->handle >= 0) {
      scePadClose(slot->handle);
    }
  }
}

X_STATUS PS4InputDriver::Setup() {
  // Either may already have been initialized by the system or the startup code; that is not an error.
  int32_t rc = sceUserServiceInitialize(nullptr);
  if (rc < 0 && uint32_t(rc) != 0x80960003u) {  // SCE_USER_SERVICE_ERROR_ALREADY_INITIALIZED
    REXLOG_WARN("PS4InputDriver: sceUserServiceInitialize: 0x{:08X}", uint32_t(rc));
  }
  rc = scePadInit();
  if (rc < 0) {
    REXLOG_ERROR("PS4InputDriver: scePadInit failed: 0x{:08X}", uint32_t(rc));
    return X_STATUS_UNSUCCESSFUL;
  }
  initialized_ = true;
  std::lock_guard<std::mutex> lock(mutex_);
  RefreshUsers();
  return X_STATUS_SUCCESS;
}

void PS4InputDriver::RefreshUsers() {
  const uint64_t now = NowMs();
  if (last_user_refresh_ms_ && now - last_user_refresh_ms_ < kUserRefreshIntervalMs) {
    return;
  }
  last_user_refresh_ms_ = now;

  OrbisUserServiceLoginUserIdList list;
  std::memset(&list, 0xFF, sizeof(list));
  if (sceUserServiceGetLoginUserIdList(&list) < 0) {
    return;
  }
  auto logged_in = [&](int32_t user_id) {
    for (int32_t id : list.userId) {
      if (id == user_id) return true;
    }
    return false;
  };
  // Users who signed out: close their pad and free the slot.
  for (auto& slot : slots_) {
    if (slot->user_id != kInvalidUserId && !logged_in(slot->user_id)) {
      REXLOG_INFO("PS4InputDriver: user 0x{:08X} signed out", uint32_t(slot->user_id));
      if (slot->handle >= 0) {
        scePadClose(slot->handle);
      }
      *slot = Slot{};
    }
  }
  // New users: open their standard pad port in the first free slot. The first signed-in user (normally the one who
  // started the game) ends up in slot 0.
  for (int32_t user_id : list.userId) {
    if (user_id == kInvalidUserId) {
      continue;
    }
    bool known = false;
    for (auto& slot : slots_) {
      known |= slot->user_id == user_id;
    }
    if (known) {
      continue;
    }
    for (auto& slot : slots_) {
      if (slot->user_id != kInvalidUserId) {
        continue;
      }
      int32_t handle = scePadOpen(user_id, ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
      if (handle < 0) {
        handle = scePadGetHandle(user_id, ORBIS_PAD_PORT_TYPE_STANDARD, 0);  // already open
      }
      if (handle < 0) {
        REXLOG_WARN("PS4InputDriver: scePadOpen for user 0x{:08X} failed: 0x{:08X}", uint32_t(user_id),
                    uint32_t(handle));
        break;
      }
      slot->user_id = user_id;
      slot->handle = handle;
      slot->id = DeviceId(next_device_id_++);
      REXLOG_INFO("PS4InputDriver: user 0x{:08X} pad handle {}", uint32_t(user_id), handle);
      break;
    }
  }
}

void PS4InputDriver::Poll(Slot& slot) {
  if (slot.handle < 0) {
    slot.connected = false;
    return;
  }
  OrbisPadData data;
  std::memset(&data, 0, sizeof(data));
  if (scePadReadState(slot.handle, &data) < 0 || !data.connected) {
    if (slot.connected) {
      slot.state = X_INPUT_STATE{};
      slot.state_changed = true;
    }
    slot.connected = false;
    return;
  }
  slot.connected = true;

  const uint32_t b = data.buttons;
  uint16_t buttons = 0;
  if (b & ORBIS_PAD_BUTTON_UP) buttons |= X_INPUT_GAMEPAD_DPAD_UP;
  if (b & ORBIS_PAD_BUTTON_DOWN) buttons |= X_INPUT_GAMEPAD_DPAD_DOWN;
  if (b & ORBIS_PAD_BUTTON_LEFT) buttons |= X_INPUT_GAMEPAD_DPAD_LEFT;
  if (b & ORBIS_PAD_BUTTON_RIGHT) buttons |= X_INPUT_GAMEPAD_DPAD_RIGHT;
  if (b & ORBIS_PAD_BUTTON_OPTIONS) buttons |= X_INPUT_GAMEPAD_START;
  if (b & ORBIS_PAD_BUTTON_TOUCH_PAD) buttons |= X_INPUT_GAMEPAD_BACK;
  if (b & ORBIS_PAD_BUTTON_L3) buttons |= X_INPUT_GAMEPAD_LEFT_THUMB;
  if (b & ORBIS_PAD_BUTTON_R3) buttons |= X_INPUT_GAMEPAD_RIGHT_THUMB;
  if (b & ORBIS_PAD_BUTTON_L1) buttons |= X_INPUT_GAMEPAD_LEFT_SHOULDER;
  if (b & ORBIS_PAD_BUTTON_R1) buttons |= X_INPUT_GAMEPAD_RIGHT_SHOULDER;
  if (b & ORBIS_PAD_BUTTON_CROSS) buttons |= X_INPUT_GAMEPAD_A;
  if (b & ORBIS_PAD_BUTTON_CIRCLE) buttons |= X_INPUT_GAMEPAD_B;
  if (b & ORBIS_PAD_BUTTON_SQUARE) buttons |= X_INPUT_GAMEPAD_X;
  if (b & ORBIS_PAD_BUTTON_TRIANGLE) buttons |= X_INPUT_GAMEPAD_Y;

  X_INPUT_GAMEPAD gamepad{};
  gamepad.buttons = buttons;
  gamepad.left_trigger = data.analogButtons.l2;
  gamepad.right_trigger = data.analogButtons.r2;
  gamepad.thumb_lx = StickAxis(data.leftStick.x, false);
  gamepad.thumb_ly = StickAxis(data.leftStick.y, true);
  gamepad.thumb_rx = StickAxis(data.rightStick.x, false);
  gamepad.thumb_ry = StickAxis(data.rightStick.y, true);

  if (std::memcmp(&gamepad, &slot.state.gamepad, sizeof(gamepad)) != 0) {
    slot.state.gamepad = gamepad;
    slot.state_changed = true;
  }
}

PS4InputDriver::Slot* PS4InputDriver::FindSlot(DeviceId id) {
  for (auto& slot : slots_) {
    if (slot->id == id && slot->id != DeviceId::kInvalid) {
      return slot->connected ? slot.get() : nullptr;
    }
  }
  return nullptr;
}

void PS4InputDriver::EnumerateDevices(std::vector<DeviceInfo>& out) {
  if (!initialized_) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  RefreshUsers();
  for (size_t i = 0; i < kSlotCount; ++i) {
    Slot& slot = *slots_[i];
    Poll(slot);
    if (!slot.connected) {
      continue;
    }
    DeviceInfo info;
    info.id = slot.id;
    info.name = "DUALSHOCK 4";
    info.guid = "ps4-user-" + std::to_string(uint32_t(slot.user_id));
    info.synthetic = false;
    out.push_back(std::move(info));
  }
}

X_RESULT PS4InputDriver::GetDeviceState(DeviceId id, X_INPUT_STATE* out_state) {
  std::lock_guard<std::mutex> lock(mutex_);
  for (auto& slot : slots_) {
    if (slot->id == id && slot->id != DeviceId::kInvalid) {
      Poll(*slot);
    }
  }
  Slot* slot = FindSlot(id);
  if (!slot) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  const bool is_active = this->is_active();
  if (is_active != slot->is_active || (is_active && slot->state_changed)) {
    slot->state.packet_number = uint32_t(slot->state.packet_number) + 1;
    slot->is_active = is_active;
    slot->state_changed = false;
  }
  std::memcpy(out_state, &slot->state, sizeof(*out_state));
  if (!is_active) {
    std::memset(&out_state->gamepad, 0, sizeof(out_state->gamepad));
  }
  return X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::GetDeviceCapabilities(DeviceId id, uint32_t flags, X_INPUT_CAPABILITIES* out_caps) {
  (void)flags;
  if (!out_caps) {
    return X_ERROR_BAD_ARGUMENTS;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (!FindSlot(id)) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  std::memset(out_caps, 0, sizeof(*out_caps));
  out_caps->type = 0x01;      // XINPUT_DEVTYPE_GAMEPAD
  out_caps->sub_type = 0x01;  // XINPUT_DEVSUBTYPE_GAMEPAD
  out_caps->flags = X_INPUT_CAPS_WIRELESS;
  out_caps->gamepad.buttons = 0xF3FF;
  out_caps->gamepad.left_trigger = 0xFF;
  out_caps->gamepad.right_trigger = 0xFF;
  out_caps->gamepad.thumb_lx = static_cast<int16_t>(0xFFFFu);
  out_caps->gamepad.thumb_ly = static_cast<int16_t>(0xFFFFu);
  out_caps->gamepad.thumb_rx = static_cast<int16_t>(0xFFFFu);
  out_caps->gamepad.thumb_ry = static_cast<int16_t>(0xFFFFu);
  out_caps->vibration.left_motor_speed = 0xFFFFu;
  out_caps->vibration.right_motor_speed = 0xFFFFu;
  return X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::SetDeviceVibration(DeviceId id, X_INPUT_VIBRATION* vibration) {
  if (!vibration) {
    return X_ERROR_BAD_ARGUMENTS;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  Slot* slot = FindSlot(id);
  if (!slot) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  OrbisPadVibeParam param;
  param.lgMotor = uint8_t(uint16_t(vibration->left_motor_speed) >> 8);
  param.smMotor = uint8_t(uint16_t(vibration->right_motor_speed) >> 8);
  return scePadSetVibration(slot->handle, &param) < 0 ? X_ERROR_FUNCTION_FAILED : X_ERROR_SUCCESS;
}

X_RESULT PS4InputDriver::GetDeviceKeystroke(DeviceId id, uint32_t flags, X_INPUT_KEYSTROKE* out_keystroke) {
  (void)flags;
  if (!out_keystroke) {
    return X_ERROR_BAD_ARGUMENTS;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  Slot* slot = FindSlot(id);
  if (!slot) {
    return X_ERROR_DEVICE_NOT_CONNECTED;
  }
  const bool is_active = this->is_active();
  const uint64_t curr_butts =
      is_active ? (static_cast<uint64_t>(static_cast<uint16_t>(slot->state.gamepad.buttons)) |
                   AnalogToKeyfield(slot->state.gamepad))
                : uint64_t(0);

  const auto guest_now = static_cast<uint32_t>(rex::chrono::Clock::QueryGuestUptimeMillis());
  if (slot->repeat_state == RepeatState::kWaiting && (slot->repeat_time + kRepeatDelayMs < guest_now)) {
    slot->repeat_state = RepeatState::kRepeating;
  }
  if (slot->repeat_state == RepeatState::kRepeating && (slot->repeat_time + kRepeatRateMs < guest_now)) {
    slot->repeat_time = guest_now;
    out_keystroke->virtual_key = uint16_t(kVkLookup.at(slot->repeat_index));
    out_keystroke->unicode = 0;
    out_keystroke->user_index = 0;
    out_keystroke->hid_code = 0;
    out_keystroke->flags = X_INPUT_KEYSTROKE_KEYDOWN | X_INPUT_KEYSTROKE_REPEAT;
    return X_ERROR_SUCCESS;
  }

  const uint64_t butts_changed = curr_butts ^ slot->key_buttons;
  if (!butts_changed) {
    return X_ERROR_EMPTY;
  }
  // Up events first, as XInput does (THUMB_UPLEFT goes up before THUMB_LEFT goes down).
  for (auto [clear_pass, pass] = std::tuple{true, 0}; pass < 2; clear_pass = false, pass++) {
    for (uint8_t i = 0; i < uint8_t(std::size(kVkLookup)); i++) {
      const uint64_t fbutton = uint64_t(1) << i;
      if (!(butts_changed & fbutton)) {
        continue;
      }
      const rex::ui::VirtualKey vk = kVkLookup.at(i);
      if (vk == rex::ui::VirtualKey::kNone) {
        continue;
      }
      out_keystroke->virtual_key = uint16_t(vk);
      out_keystroke->unicode = 0;
      out_keystroke->user_index = 0;
      out_keystroke->hid_code = 0;
      const bool is_pressed = curr_butts & fbutton;
      if (clear_pass && !is_pressed) {
        out_keystroke->flags = X_INPUT_KEYSTROKE_KEYUP;
        slot->key_buttons &= ~fbutton;
        slot->repeat_state = RepeatState::kIdle;
        return X_ERROR_SUCCESS;
      }
      if (!clear_pass && is_pressed) {
        out_keystroke->flags = X_INPUT_KEYSTROKE_KEYDOWN;
        slot->key_buttons |= fbutton;
        slot->repeat_state = RepeatState::kWaiting;
        slot->repeat_index = i;
        slot->repeat_time = guest_now;
        return X_ERROR_SUCCESS;
      }
    }
  }
  return X_ERROR_EMPTY;
}

}  // namespace rex::input::ps4
