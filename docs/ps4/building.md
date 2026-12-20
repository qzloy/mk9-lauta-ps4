# PS4 build (work in progress)

The PS4 port builds the same SDK and game as the PC, the Switch and Android, as one static eboot for jailbroken
consoles (GoldHEN). It reuses the PS4 groundwork of [SMW](https://github.com/iHaiDeeZ/SMW) (MIT): clang 21 and libc++ 21
on PacBrew's OpenOrbis toolchain, SMW's runtime (heap, crash logger, link script, `create-fself`, `make-pkg.sh`), and
[Crema](https://github.com/iHaiDeeZ/Crema)'s port of Mesa's RADV, so the SDK's Vulkan renderer runs on the PS4 GPU.

**State on a console (2026-12-18):** the smoke test runs fully (picture, pad, audio, quitting). The game starts,
finds its files, reaches its main loop and shows one frame, then waits: the boot trace's `alive` lines (every 10 s)
show what stops moving.

**The game's eboot and `.pkg` hold code translated from your own `default.xex`. Build them yourself and do not
share them.**

## Status

| Part | State |
|---|---|
| Toolchain file (`tools/ps4/cmake/ps4-mk9.cmake`, on SMW's toolchain) | done |
| `rex/platform.h`: `REX_PLATFORM_PS4` (with `REX_PLATFORM_LINUX` for the POSIX layer) | done |
| rexcore, rexfilesystem, rexruntime, rexgpu-xenos | link |
| Guest memory on direct memory (`sdk/src/core/guest_memory_ps4.cpp`) | runs: one mapping per chunk, moved between views on fault |
| Window and Vulkan presenter on VideoOut (`window_ps4.cpp`, `ps4_vk_wsi.cpp`, after SMW) | links |
| DualShock 4 input (`input/ps4/ps4_input_driver.cpp`, `input_backend = "ps4"`) | links |
| Audio on sceAudioOut (`audio/ps4/ps4_audio_system.cpp`) | links |
| Smoke test eboot and `.pkg` (`tools/ps4/smoke`) | runs on a console |
| The game (`app/`): eboot | starts on a console; stops after its first frame |
| Renut's renderer | not yet (plume's Vulkan back end on VideoOut is still to do); the emulated Xenos GPU draws |
| Options screen, first-run screens, touch controls, online play, updater | left out (`app/src/mk9_ps4_stubs.cpp`) |

Expect the emulated Xenos GPU to be slow: on the Switch it was too slow to play, which is why Renut exists.
Making Renut run on the PS4 is the next big piece of work.

## Toolchain (Linux or WSL)

1. PacBrew's OpenOrbis packages (SMW's `scripts/fetch-pacbrew.sh <root>`): `<root>/opt/pacbrew/ps4/openorbis`.
2. SMW's PS4 SDK (a sysroot with libc++ 21, and RADV): the `sdk-1` release of SMW, `SMW-PS4-SDK-1.tar.xz`, SHA-256
   `15e7927cb01fa877c04ef59beca33907cb7fe3d39b035e3e296661c3a0f2e026`.
3. A checkout of SMW itself (its `toolchain/`, `port/` and `scripts/make-pkg.sh` are used from there; tested at
   commit `2e8c2adf`).
4. LLVM 21: the LLVM 21.1.8 release, unpacked anywhere. Add a `bin` folder to the PATH with `clang-21`, `clang++-21`,
   `ld.lld-21`, `llvm-ar-21`, `llvm-ranlib-21`, `llvm-strip-21` and `llvm-objcopy-21`, each a link to the
   release's tool of the same name without the suffix.
5. A glslangValidator for the host, built from the SDK's copy:
   `cmake -S sdk/thirdparty/glslang -B ~/ps4tc/glslang-host -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_OPT=OFF
   -DGLSLANG_TESTS=OFF -DENABLE_HLSL=OFF && ninja -C ~/ps4tc/glslang-host glslangValidator`.
6. The SDK's third-party sources: `python3 tools/fetch_thirdparty.py`.
7. Python 3 with Pillow, for the `.pkg`'s pictures.

Put the variables in one file, for example `~/ps4tc/env.sh`:

```sh
export OPENORBIS=$HOME/ps4tc/pb/opt/pacbrew/ps4/openorbis
export PS4_SDK=$HOME/ps4tc/smw-ps4-sdk
export PS4_SYSROOT=$PS4_SDK/sysroot
export PS4_SMW=$HOME/ps4tc/SMW
export PS4_LLVM=$HOME/ps4tc/LLVM-21.1.8-Linux-X64
export PATH=$HOME/ps4tc/bin:$PS4_LLVM/bin:$PATH
```

## Updating without building: eboot patches

Building the game's eboot means compiling a few hundred MB of generated code, which can take hours on a small
machine. Whoever has built it can pass on each new eboot as an xdelta3 patch against the one before (kilobytes to a
few MB), and the console's owner only needs the packaging part of the toolchain (OpenOrbis, SMW's checkout, Python
with Pillow, `xdelta3`):

1. Once: unpack the first eboot to `out/ps4-eboot/eboot.bin`.
2. For each patch: `tools/ps4/patch-eboot.sh ~/mk9-eboot_FROM_TO.xd3 01.07` checks the patch against your eboot,
   applies it, and builds `out/ps4-pkg/MK9-Lauta-PS4_v01.07.pkg`.

To make a patch from two eboots: `xdelta3 -e -9 -s old/eboot.bin new/eboot.bin mk9-eboot_FROM_TO.xd3`, with FROM and
TO the first 12 hex digits of each one's SHA-256. The eboot and its patches hold code translated from a copy of the
game: they are only for the console of whoever owns that copy.

## The smoke test (no game code)

`tools/ps4/smoke` is a small app on the same SDK: an ImGui window drawn through RADV and VideoOut, the DualShock 4's
state, and a 440 Hz tone while Cross is held. OPTIONS together with the touch pad quits. It checks the toolchain,
the presenter, input and audio before the game is involved.

```sh
. ~/ps4tc/env.sh
cmake -S tools/ps4/smoke -B out/ps4-smoke -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF
ninja -C out/ps4-smoke rexps4smoke_eboot
PS4_TITLE_ID=RXSM00001 PS4_TITLE="ReXGlue PS4 smoke test" PS4_LABEL=REXPS4SMOKE00000 \
  tools/ps4/make-pkg.sh out/ps4-smoke/rexps4smoke_eboot/eboot.bin
```

Its log, `boot-trace.log` and `crash.log` go to `/data/rexps4smoke`.

## The game

1. **Codegen, on your machine, from your own disc:** as for the PC (`docs/building.md`): `assets/game_root` with the
   extracted disc, the host `rexglue` built, then `tools/codegen.sh`. This writes `app/generated`.
2. **The eboot:**

   ```sh
   . ~/ps4tc/env.sh
   cmake -S app -B out/ps4 -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF \
     -DREXSDK_DIR=$PWD/sdk -DSA2_GLSLANG_VALIDATOR=$HOME/ps4tc/glslang-host/StandAlone/glslangValidator
   ninja -C out/ps4 mk9_eboot
   ```

3. **The `.pkg`:** `tools/ps4/make-pkg.sh out/ps4/mk9_eboot/eboot.bin`. It writes `out/ps4-pkg/MK9-Lauta-PS4_v<version>.pkg`
   (`PS4_PKG_NAME` changes the name), with title ID `MKLT00001`; `PS4_TITLE_ID`, `PS4_TITLE`, `PS4_VERSION` and `PS4_LABEL` change those. The icon and background
   come from `app/icon.jpg`, or from your own picture: `PS4_ICON=~/Pictures/my-icon.jpg tools/ps4/make-pkg.sh ...`
   (any size or shape: the middle square becomes the 512x512 icon). `PS4_SPLASH` sets the full-screen picture the app draws as soon as it starts (`splash.rgba` in the package, also `sce_sys/pic0.png`). `PS4_BACKGROUND` sets the 1920x1080 picture
   shown while the app is selected (default: the icon's picture; a square or portrait one is shown whole on a
   blurred, darkened copy of itself). Or keep your pictures in `~/mk9-pictures` (`PS4_PICTURES` to move it): `icon.*` is
   the icon and `splash.*` both the splash and the background whenever those variables are not set; every build
   then uses them. The package is a plain homebrew title (SMW's `SFO_STYLE=plain`: PAID
   `0x3800000000000035`, which gives the eboot the larger direct-memory budget).
4. **On the console (FTP):**
   - `/data/mk9-lauta/game_root/`: your extracted disc, with `default.xex` (without `$SystemUpdate`).
   - `/data/mk9-lauta/`: `mk9.toml` (written on the first start, the player's settings) and the game's logs.
   - `/data/mk9-lauta/boot-trace.log` and `crash.log`: SMW's crash logger, built with the app's folder in place of
     SMW's own `/data/SMW` (`REXGLUE_PS4_DATA_DIR`, `sdk/cmake/rexglue_ps4.cmake`). The boot trace has the startup
     steps (`REX_PS4_TRACE`) and every warning and error of the log, written at once. The addresses in `crash.log`
     map to source lines with `llvm-symbolizer` against `out/ps4/mk9_eboot/mk9.oelf`, which has line tables.
   - `/data/Crema/gpu/`: RADV's own logs (`radv-ps4.log`, GPU faults and hangs).

Fixed settings for the PS4 are compiled in from `app/mk9_ps4_defaults.toml` (Xenos GPU, DualShock 4 input, logging to
a file). The player's template is `app/mk9_ps4.toml`.

## What to check first on a console

- The smoke test: a picture, the pad's state, sound.
- Guest memory maps the same direct memory at several addresses (the 360's mirrors of physical memory). If Orbis
  refuses the second mapping, `RexGmCommit` logs the view that failed.
- Orbis' page size is taken as 16 KiB (`memory_switch.cpp`, `guest_memory_ps4.cpp`).
- Signals: OpenOrbis' headers carry Linux signal numbers and flags, the kernel takes FreeBSD's. Every C and C++
  file of the PS4 build force-includes `sdk/include/rex/platform/ps4_signal_abi.h`, which puts FreeBSD's in. The
  SDK's thread signals are SIGWINCH and SIGINFO there (SIGUSR1 and SIGPROF are SMW's sampler's).
- Protection faults may arrive as SIGBUS (FreeBSD) as well as SIGSEGV: both go to the SDK's handler. A fault the
  SDK does not handle goes on to SMW's crash logger.
- Frame time with the emulated GPU.
