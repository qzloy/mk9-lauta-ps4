# mk9-lauta (2026-12-17): PS4 smoke test of the ReXGlue SDK, without the game (docs/ps4/building.md).
#
# Shows that the SDK's PS4 back ends work on a console before the game is involved: VideoOut + Crema's RADV through the
# SDK's Vulkan presenter (an ImGui window), the DualShock 4 through the SDK's input driver (its state on screen), and
# sceAudioOut (a quiet 440 Hz tone while Cross is held). Builds eboot.bin; tools/ps4/make-pkg.sh packs it.
#
#   . ~/ps4tc/env.sh
#   cmake -S tools/ps4/smoke -B out/ps4-smoke -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_TOOLCHAIN_FILE=tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF
#   ninja -C out/ps4-smoke rexps4smoke_eboot
cmake_minimum_required(VERSION 3.25)
project(rexps4smoke LANGUAGES C CXX ASM)
include(${PS4_LOVE_STYLE})
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../sdk sdk)

add_executable(rexps4smoke smoke.cpp)
rexglue_ps4_configure_target(rexps4smoke GPU_PLUGINS xenos)
rexglue_ps4_add_eboot(rexps4smoke)
# Its log and settings: /data/rexps4smoke on the console.
target_compile_definitions(rexcore PRIVATE REX_PS4_DATA_DIR="/data/rexps4smoke")
