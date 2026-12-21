# Other PS4 ports, and what we take from them

Ports that ran into the same problems before us. Check them for fixes before writing one:
`tools/ps4/check-refs.sh` lists the ones that changed since they were last read (`--update` records
them as read). The commits last read are in `tools/ps4/references.txt`.

| Port | Why it matters here |
|---|---|
| [OnlyMoisties/skate3-ps4](https://github.com/OnlyMoisties/skate3-ps4) | **Closest match**: an Xbox 360 game on the same ReXGlue SDK, Mesa RADV and VideoOut, fully playable. Its README lists every boot bug in order, and `patches/rexglue-sdk.patch` holds its SDK changes. |
| [mchughalex/skate3recomp](https://github.com/mchughalex/skate3recomp) | The PC port skate3-ps4 starts from. |
| [plastikman/gta4-ps4](https://github.com/plastikman/gta4-ps4) | GTA IV (Xbox 360) on ReXGlue for PS4, playable. `ps4/HANDOFF-2026-11-02.md` is a day-by-day log of hangs, memory faults and fixes; the SDK is in `glue/rexglue-sdk-main` (`src/core/memory_ps4.cpp`, `src/core/threading_ps4.cpp`). |
| [iHaiDeeZ/SMW](https://github.com/iHaiDeeZ/SMW) | Our base: toolchain, runtime (heap, crash log, sampler, thread stacks), packaging. |
| [iHaiDeeZ/ps4-kit](https://github.com/iHaiDeeZ/ps4-kit) | The shared base of iHaiDeeZ's ports, newer than the copy in SMW: a starvation guard, thread priorities by name, the kernel's view of every thread. |
| [iHaiDeeZ/DolphinPS4](https://github.com/iHaiDeeZ/DolphinPS4) | An emulator on the same runtime: hang dumps, fault handling. |
| [fatzyk/nfsu2ps4](https://github.com/fatzyk/nfsu2ps4) | An Xbox (original) static recompilation on PS4: GPU submission errors. |
| [sumadeumas/pso-plus-recomp](https://github.com/sumadeumas/pso-plus-recomp) | A GameCube static recompilation on PS4. |
| [iHaiDeeZ/OpenCE-PS4](https://github.com/iHaiDeeZ/OpenCE-PS4) | A 32-bit-pointer game on PS4. |
| [CaptainTuckerRvB/PS4-Native-Ports-Recomps-Emulators-Apps-Directory](https://github.com/CaptainTuckerRvB/PS4-Native-Ports-Recomps-Emulators-Apps-Directory) | The community's list of PS4 ports: watch it for new ones (`docs/native-ports.md`). |

## Taken so far

- **Thread priorities** (gta4-ps4, skate3-ps4): ReXGlue sets guest threads to SCHED_FIFO 1 or 2. Orbis
  priorities run 256 to 767, and GTA IV's threads starved. On PS4 we now keep the default priority
  (`sdk/src/core/threading_posix.cpp`).
- **The 0xE0000000 view's 4 KB offset** (skate3-ps4, `REX_PHYS_HOST_OFFSET` in the codegen's pch template): Orbis's
  16 KB pages turn on the kernel's +0x1000 for that view (as on Windows), and the recompiled code must add it too, as
  Skate 3 does. Without it the game and the kernel saw that memory 4 KB apart (a critical section read as taken with
  no owner). GTA IV's way (no offset anywhere) fixed that but broke the GPU: MK9 hands the GPU addresses with the
  Xbox's +0x1000, so its command buffers and fences were read 4 KB off (patch 5's log showed them 4 KB away).
- **Overlapping copies** (skate3-ps4): musl's `memcpy` copies forward and corrupted Skate 3's image when
  applying its title update. Our SDK already uses `memmove` in all three places, and MK9 needs no title update.

- Guest thread host stacks: 4 MiB on PS4, not 16 MiB (gta4-ps4 uses 2 MiB; SMW's shim raises any stack to 4 MiB).
  16 MiB ran out of flexible memory after ~20 threads (01.13: CreateThread failed, C0000017).
- Our own findings, for the record (01.15-01.18): host reads of watched physical pages through the guest's view
  (no chunk ping-pong between views), threads waiting for SMW's overflow heap, at most 3 pipeline threads, and two
  GPU-thread costs from the profile (a register lookup per write, type-0 runs one register at a time): 42 -> 60 fps.

## Still to try

- **Physical memory views** (skate3-ps4, gta4-ps4): both map the same direct memory at several
  addresses at once (Skate 3 in 1 MB chunks, mapped into every view; GTA IV with
  `sceKernelMapNamedDirectMemory`, 16 KiB alignment). Our first console run got EBUSY (0x80020010)
  for that, so we move each 64 KiB chunk to the view that touches it. If chunks start moving back and
  forth, retry their way: look at the flags and the alignment we passed.
- **Multi-object waits** (skate3-ps4): register waiters on each handle instead of polling every 1 ms.
  It saved Skate 3 a lot of CPU. Our untimed waits already block on a condition variable.
- **`fma`** (skate3-ps4): Jaguar has no FMA unit. Use `-fno-builtin-fma` and an inline multiply-add
  instead of musl's software `fma`, about 12% of CPU in Skate 3.
- **Memory** (skate3-ps4): thread stacks from direct memory (flexible memory ran out after a handful of
  16 MB stacks; error C0000017), and guest stacks 4 MB instead of 16 MB.
- **Presenter** (skate3-ps4): the "paint already requested" flag could stick and freeze the display
  while the game kept running. On PS4, forward every request.
- **Keyboard** (skate3-ps4): `XamShowKeyboardUI` through `sceImeDialog` (SCE's `wchar_t` is 16 bits).
