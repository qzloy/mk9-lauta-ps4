/**
 * @file        rex/ui/surface_ps4.h
 * @brief       Presentation surface on the PS4's VideoOut (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * There is one screen and no window system: the Vulkan surface is a VK_EXT_headless_surface, and the swapchain
 * behind it (src/ui/vulkan/ps4_vk_wsi.cpp) flips 1920x1080 VideoOut buffers; the system scales them for the TV.
 */

#pragma once

#include <rex/ui/surface.h>

namespace rex::ui {

class PS4VideoOutSurface final : public Surface {
 public:
  static constexpr uint32_t kWidth = 1920;
  static constexpr uint32_t kHeight = 1080;

  TypeIndex GetType() const override { return kTypeIndex_PS4VideoOut; }

 protected:
  bool GetSizeImpl(uint32_t& width_out, uint32_t& height_out) const override {
    width_out = kWidth;
    height_out = kHeight;
    return true;
  }
};

}  // namespace rex::ui
