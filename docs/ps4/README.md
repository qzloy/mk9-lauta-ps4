# mk9-lauta on the PS4

A PS4 build of mk9-lauta for jailbroken consoles (GoldHEN). It is made from **your own copy of Mortal Kombat
Komplete Edition for the Xbox 360**: the game's code is recompiled from your `default.xex` on your machine, and the
game's files are copied to the console. This repository has no game code, no game files and no artwork. You
bring all three.

**State (2026-12-21): playable.** Tested on a PS4 Pro on firmware 14.02 with GoldHEN: almost everything tested works,
the game's menus (Options and the pause menu included), Story and fight after fight at a steady 60 fps, through
the SDK's emulated Xenos GPU on [Crema](https://github.com/iHaiDeeZ/Crema)'s RADV. Known issues:

- At the first fight after a start, the picture can glitch for a few seconds while shaders are compiled. Later fights
  are clean.
- Online play and the PC-only extras (the F1 and F2 windows, the first-run installer, the updater) are left out
  (`app/src/mk9_ps4_stubs.cpp`). The game's own menus, Options included, work.

> **About this port: it was vibecoded with [Claude](https://claude.ai).** The person who put it together is not a
> console developer: the code, fixes and docs were written with Claude Code, and tested on a real PS4 Pro. Support is
> limited, so expect rough edges. If you have the skills to help (PS4 homebrew, ReXGlue, Vulkan/RADV, the
> Xenos GPU), issues and pull requests are very welcome.

> **Never share what you build.** The eboot, the `.pkg`, the generated code (`app/generated`) and any eboot patch
> hold code recompiled from your copy of the game. They are for your own console. Share this repository, not
> your build.

## What you need

- Your own Xbox 360 disc of Mortal Kombat Komplete Edition, as an ISO (dumped from the disc you own).
- A PS4 or PS4 Pro on a firmware GoldHEN supports (tested: PS4 Pro, 14.02), with GoldHEN running and its FTP
  server on.
- Linux, or WSL 2 on Windows (Ubuntu 24.04 tested), with about 60 GB free and 16 GB of RAM or more. Building the
  game takes hours on a small machine.
- Optionally, two pictures of your own for the home screen (see "Your own pictures").

## 1. Toolchain

Install the system packages, then let the setup script fetch the rest into `~/ps4tc`:

```bash
sudo apt install -y git curl xz-utils cmake ninja-build python3 python3-pil xdelta3 clang
tools/ps4/setup-toolchain.sh
```

It downloads and checks:

- [PacBrew](https://github.com/PacBrew)'s OpenOrbis packages: headers, libc, `create-fself`, `create-gp4` and PkgTool.
- [SMW](https://github.com/iHaiDeeZ/SMW) at the tested commit. Its toolchain file, runtime (heap, crash logger,
  sampler) and `make-pkg.sh` are used from there.
- SMW's PS4 SDK release `sdk-1` (the libc++ 21 sysroot and RADV).
- LLVM 21.1.8.
- A host `glslangValidator`, built from the SDK's copy.
- The SDK's third-party sources (`tools/fetch_thirdparty.py`).

It writes `~/ps4tc/env.sh`. Load it in every shell you build from:

```bash
. ~/ps4tc/env.sh
```

The script skips every step that is already done. A different folder: `tools/ps4/setup-toolchain.sh /some/dir`.

## 2. Your game files

Extract your ISO into `assets/game_root` (the folder is ignored by git):

```bash
python3 tools/extract_iso.py /path/to/your-game.iso -o assets/game_root
```

`assets/game_root/default.xex` must exist afterwards.

## 3. Recompile the game's code

Build the SDK's code generator for your machine, then run it on your `default.xex`. Check the packages for the
host build first with `tools/linux/check_deps.sh`.

```bash
cmake -S sdk -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21 -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2
```

```bash
cmake --build out/host --target rexglue
```

```bash
tools/codegen.sh
```

This writes `app/generated`, a few hundred MB of C++ (the log is `out/codegen.log`). It is yours alone: don't
commit or share it.

## 4. Build the eboot

```bash
cmake -S app -B out/ps4 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF -DREXSDK_DIR=$PWD/sdk -DSA2_GLSLANG_VALIDATOR=$PS4_GLSLANG
```

```bash
ninja -C out/ps4 mk9_eboot
```

With less than 16 GB of RAM, limit the jobs: `ninja -C out/ps4 -j2 mk9_eboot`. The result is
`out/ps4/mk9_eboot/eboot.bin`.

## 5. Your own pictures

The package's icon, its home-screen background and the full-screen picture shown while the game starts come
from pictures **you** choose. No artwork is shipped with this repository. Put them in `~/mk9-pictures`:

| File | Used for | Best size |
|---|---|---|
| `icon.png` or `icon.jpg` | the home-screen icon | square, 512×512 or larger (the middle square is used) |
| `splash.png` or `splash.jpg` | the start screen, and the background while the icon is selected | 16:9, 1920×1080 or larger |

```bash
mkdir -p ~/mk9-pictures
```

```bash
cp /path/to/your-icon.png ~/mk9-pictures/icon.png
```

```bash
cp /path/to/your-wallpaper.jpg ~/mk9-pictures/splash.jpg
```

Every build uses them from then on. Without them the package gets a plain text icon ("MK9 / LAUTA · PS4" on a dark
ground) and a matching background.

Tips:

- Crop out rating labels, logos of the publisher and store badges, so the icon looks like a console icon.
- To keep your pictures elsewhere, use `PS4_PICTURES=/some/folder`. To set one picture just once, use `PS4_ICON=`,
  `PS4_SPLASH=` or `PS4_BACKGROUND=` in front of the command below.
- PNG, JPEG and AVIF are read.

## 6. Make the `.pkg`

```bash
PS4_VERSION=01.00 tools/ps4/make-pkg.sh out/ps4/mk9_eboot/eboot.bin
```

This writes `out/ps4-pkg/MK9-Lauta-PS4_v01.00.pkg`, title ID `MKLT00001`. The variables `PS4_TITLE_ID`,
`PS4_TITLE`, `PS4_LABEL` and `PS4_PKG_NAME` change the rest. The package is a plain homebrew title, which gives the
game the larger direct-memory budget. On WSL, copy it to Windows with `cp out/ps4-pkg/*.pkg /mnt/c/Users/<you>/Desktop/`.

## 7. On the console

1. Install the `.pkg` with GoldHEN's Package Installer (or a remote package installer).
2. Over FTP, copy your extracted game to `/data/mk9-lauta/game_root/`: everything in `assets/game_root`, with
   `default.xex`, but without the `$SystemUpdate` folder.
3. Start "Mortal Kombat Komplete Edition (mk9-lauta)". The first start writes the player's settings to
   `/data/mk9-lauta/mk9.toml`.

The first launch compiles shaders and is slower. Later launches reuse what it compiled (kept under `/data/mk9-lauta`).

## Logs and problems

Everything is in `/data/mk9-lauta`, which you can fetch over FTP:

| File | What's in it |
|---|---|
| `boot-trace.log` | the startup steps, every warning and error, and an `alive` line every 10 s (frames shown, memory faults). Start here. |
| `crash.log` | SMW's crash logger: the signal, the registers and the stack. |
| `waits.log`, `stacks.log` | what each thread is waiting for, when the game hangs. |
| `samples.log` | a CPU profile, only when an empty file named `profile` exists in `/data/mk9-lauta`. Delete the file afterwards: profiling costs speed. |
| `/data/Crema/gpu/radv-ps4.log` | RADV's own log: GPU faults and hangs. |

The addresses in `crash.log` map to source lines with `llvm-symbolizer --obj out/ps4/mk9_eboot/mk9.oelf <address>`. A
profile is summed per function with `tools/ps4/samples-report.py samples.log out/ps4/mk9_eboot/mk9.oelf`. Keep the
`mk9.oelf` of each eboot you install: it is what makes its logs readable.

Fixed settings for the PS4 are compiled in from `app/mk9_ps4_defaults.toml` (Xenos GPU, DualShock 4 input, logging to
a file). The player's template is `app/mk9_ps4.toml`.

## Building on one machine, testing on another

If you build on a fast machine and package elsewhere (for example a small PC next to the console), you don't need
to move the whole eboot after each change. Send an xdelta3 patch instead:

- On the build machine, for two eboots of yours: `xdelta3 -e -9 -s old/eboot.bin new/eboot.bin mk9-eboot_FROM_TO.xd3`.
  FROM and TO are the first 12 hex digits of each eboot's SHA-256.
- On the packaging machine (it needs only the toolchain of step 1): once, put the first eboot in
  `out/ps4-eboot/eboot.bin`. Then for each patch, `tools/ps4/patch-eboot.sh mk9-eboot_FROM_TO.xd3 01.01` checks
  it, applies it, and builds `out/ps4-pkg/MK9-Lauta-PS4_v01.01.pkg`.

Patches carry game code just as the eboot does: keep them between your own machines.

## The smoke test (no game code)

`tools/ps4/smoke` is a small app on the same SDK. It shows an ImGui window drawn through RADV and VideoOut and the
DualShock 4's state, and plays a 440 Hz tone while Cross is held. OPTIONS together with the touch pad quits. Use it
to check your toolchain before spending hours on the game:

```bash
cmake -S tools/ps4/smoke -B out/ps4-smoke -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/ps4/cmake/ps4-mk9.cmake -DREXGLUE_ENABLE_TRACY=OFF
```

```bash
ninja -C out/ps4-smoke rexps4smoke_eboot
```

```bash
PS4_TITLE_ID=RXSM00001 PS4_TITLE="ReXGlue PS4 smoke test" PS4_LABEL=REXPS4SMOKE00000 PS4_PKG_NAME=ReXGlue-PS4-Smoke tools/ps4/make-pkg.sh out/ps4-smoke/rexps4smoke_eboot/eboot.bin
```

Its logs go to `/data/rexps4smoke`.

## How the port works

| Part | Where |
|---|---|
| Toolchain: clang 21 and libc++ 21 on OpenOrbis, after SMW | `tools/ps4/cmake/ps4-mk9.cmake`, `sdk/cmake/rexglue_ps4.cmake` |
| `REX_PLATFORM_PS4`, with `REX_PLATFORM_LINUX` for the POSIX layer | `sdk/include/rex/platform.h` |
| FreeBSD's signal numbers in place of OpenOrbis' Linux ones | `sdk/include/rex/platform/ps4_signal_abi.h` (force-included) |
| Guest memory on direct memory: one mapping per 64 KiB chunk, moved between the 360's mirror views on fault | `sdk/src/core/guest_memory_ps4.cpp` |
| Window and Vulkan presenter on VideoOut | `window_ps4.cpp`, `ps4_vk_wsi.cpp` |
| DualShock 4 input; audio on sceAudioOut | `input/ps4/ps4_input_driver.cpp`, `audio/ps4/ps4_audio_system.cpp` |
| SMW's runtime: dlmalloc heap with an overflow heap, 4 MiB thread stacks, crash logger, sampler | copied and patched by `sdk/cmake/rexglue_ps4.cmake` |
| The GPU command thread's fast paths (register ranges written at once) | `sdk/src/graphics/command_processor.cpp` |

`docs/ps4/references.md` lists the other PS4 ports this one learned from, with what each one solved.
`tools/ps4/check-refs.sh` checks them for new commits.

## Credits

- [machinebreak/mk9-lauta](https://github.com/machinebreak/mk9-lauta) and its ReXGlue SDK, which this port builds on.
- [SMW](https://github.com/iHaiDeeZ/SMW) (MIT): the PS4 toolchain, runtime, SDK release and packaging.
- [Crema](https://github.com/iHaiDeeZ/Crema): Mesa's RADV on the PS4.
- [skate3-ps4](https://github.com/OnlyMoisties/skate3-ps4) by OnlyMoisties: Skate 3 on the same ReXGlue SDK and RADV.
  Its notes and SDK patch showed the 0xE0000000 view's 4 KiB offset the recompiled code must add, and the trouble
  with ReXGlue's real-time thread priorities on Orbis.
- [gta4-ps4](https://github.com/plastikman/gta4-ps4) by plastikman: GTA IV on ReXGlue for the PS4. Its day-by-day log
  of hangs and fixes pointed to the same thread priorities, and to smaller host stacks for guest threads, which
  fixed the out-of-memory crash when the game creates its threads.
- [OpenOrbis](https://github.com/OpenOrbis) and [PacBrew](https://github.com/PacBrew): the homebrew toolchain.
- [GoldHEN](https://github.com/GoldHEN/GoldHEN): the homebrew enabler.

See `THIRD_PARTY_NOTICES.md` for licences.
