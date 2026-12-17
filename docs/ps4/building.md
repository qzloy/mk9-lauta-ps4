# PS4 build (work in progress)

The PS4 port builds the same SDK and game as the PC, the Switch and Android, as one static eboot for jailbroken
consoles (GoldHEN). It reuses the PS4 groundwork of [SMW](https://github.com/iHaiDeeZ/SMW): clang 21 and libc++ 21 on
PacBrew's OpenOrbis toolchain, and [Crema](https://github.com/iHaiDeeZ/Crema)'s port of Mesa's RADV, so the SDK's
Vulkan renderer runs on the PS4 GPU.

## Status

| Part | State |
|---|---|
| Toolchain file (`tools/ps4/cmake/ps4-mk9.cmake`) | done: configures as `ps4-amd64` with clang 21 |
| `rex/platform.h`: `REX_PLATFORM_PS4` (with `REX_PLATFORM_LINUX` for the POSIX layer) | done |
| rexcore: POSIX layer with PS4 branches (FreeBSD signal context, SIGUSR signals, thread names) | compiles |
| Guest memory on direct memory (`sdk/src/core/guest_memory_ps4.cpp`) | compiles; **untested on a console** |
| FFmpeg config (`config_ps4_x86_64.h`), RenderDoc off, `xam_net` select | compiles |
| rexfilesystem, rexruntime, rexgpu-xenos | compile, apart from the backends below |
| Window and Vulkan presenter on VideoOut (`window_ps4.cpp`, `windowed_app_context_ps4.cpp`) | not written |
| DualShock 4 input (`input/ps4/ps4_input_driver.cpp`) | not written |
| Audio on sceAudioOut (`audio/ps4/ps4_audio_system.cpp`) | not written |
| The game (`app/`) for the PS4, eboot, `param.sfo`, `.pkg` | not written |

## Toolchain (Linux or WSL)

1. PacBrew's OpenOrbis packages (SMW's `scripts/fetch-pacbrew.sh <root>`): `<root>/opt/pacbrew/ps4/openorbis`.
2. SMW's PS4 SDK (sysroot with libc++ 21, and RADV): the `sdk-1` release of SMW, `SMW-PS4-SDK-1.tar.xz`, SHA-256
   `15e7927cb01fa877c04ef59beca33907cb7fe3d39b035e3e296661c3a0f2e026`.
3. LLVM 21 (`clang-21` on the PATH, or the LLVM 21.1.8 release unpacked anywhere).
4. The SDK's third-party sources: `python3 tools/fetch_thirdparty.py`.

```sh
export OPENORBIS=<root>/opt/pacbrew/ps4/openorbis PS4_SDK=<smw-ps4-sdk> PS4_LLVM=<LLVM 21 prefix>
cmake -S sdk -B out/ps4-sdk -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF
ninja -C out/ps4-sdk rexcore rexfilesystem
```

## What to check first on a console

- Guest memory maps the same direct memory at several addresses (the 360's mirrors of physical memory). If Orbis
  refuses the second mapping, `RexGmCommit` logs the view that failed.
- Orbis' page size is taken as 16 KiB (`memory_switch.cpp`, `guest_memory_ps4.cpp`).
- Protection faults may arrive as SIGBUS (FreeBSD) as well as SIGSEGV: both go to the SDK's handler.
