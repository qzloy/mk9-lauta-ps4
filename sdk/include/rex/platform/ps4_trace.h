/**
 * @file        rex/platform/ps4_trace.h
 * @brief       Startup milestones in the PS4 boot trace (mk9-lauta, 2026-12-17)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * REX_PS4_TRACE("step %d", n) appends a line to <app folder>/boot-trace.log through SMW's crash logger
 * (port/ps4_crashlog.cpp, linked into every PS4 eboot): written at once with one write(), so the last line shows
 * how far an app got when the system ends it before its own log is flushed. Nothing on other platforms.
 */
#pragma once

#if defined(__PS4__)
#include <cstdio>

extern "C" void ps4_boot_trace(const char* stage);

#define REX_PS4_TRACE(...)                              \
  do {                                                  \
    char rex_ps4_trace_line_[512];                      \
    std::snprintf(rex_ps4_trace_line_, sizeof(rex_ps4_trace_line_), __VA_ARGS__); \
    ps4_boot_trace(rex_ps4_trace_line_);                \
  } while (0)
#else
#define REX_PS4_TRACE(...) ((void)0)
#endif
