/* FFmpeg configuration for the PS4 (Orbis, x86_64, OpenOrbis' musl with clang 21). mk9-lauta (2026-12-17).
 *
 * As config_switch_aarch64.h does for Horizon: Linux/x86_64 is the closest (same CPU family, pthreads, a POSIX-ish C
 * library), with off what musl on Orbis lacks or what has no meaning in an eboot. The SDK only builds the decoders
 * it lists (xmaframes, wmav2, mp3). */
#pragma once
#include "config_linux_x86_64.h"

#undef OS_NAME
#define OS_NAME freebsd
#undef HAVE_SCHED_GETAFFINITY
#define HAVE_SCHED_GETAFFINITY 0
#undef HAVE_MMAP
#define HAVE_MMAP 0
#undef HAVE_SYSCONF
#define HAVE_SYSCONF 0
#undef HAVE_SYMVER
#define HAVE_SYMVER 0
#undef HAVE_SYS_SOUNDCARD_H
#define HAVE_SYS_SOUNDCARD_H 0
#undef HAVE_GLOB
#define HAVE_GLOB 0
#undef HAVE_PTHREAD_CANCEL
#define HAVE_PTHREAD_CANCEL 0
#undef CONFIG_ICONV
#define CONFIG_ICONV 0
#undef CONFIG_PIC
#define CONFIG_PIC 1
