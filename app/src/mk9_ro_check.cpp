// mk9-lauta (2026-12-18): tools/ro_constants.py's check of folded read-only constants (the generated pch declares
// both): defined in src/renut_engine/sa2_compat/sa2_compat.cpp when Renut is linked, here when it is not (the PS4).
#include <rex/logging.h>

extern "C" volatile unsigned long long g_rex_ro_checked = 0;
extern "C" void RexRoMismatch(unsigned address) noexcept {
  REXLOG_ERROR("ro_constants: the read-only word at {:08X} is not the executable's (a folded constant is wrong)",
               address);
}
