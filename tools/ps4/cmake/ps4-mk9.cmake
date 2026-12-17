# mk9-lauta (2026-12-17): PS4 toolchain (docs/ps4/building.md).
#
# SMW's PS4 toolchain (github.com/iHaiDeeZ/SMW, MIT), used as it is from a checkout of it: PacBrew's OpenOrbis (CRT,
# musl C library, libkernel and Sce* stubs, create-fself, PkgTool) with clang 21 and libc++ 21 (toolchain/
# ps4-smw.cmake), plus the eboot set-up that was worked out on consoles (toolchain/ps4-love-style.cmake: the linker
# script that keeps prioritised constructors and per-symbol data sections, the malloc family on its own heap,
# pthread_once/mmap/clock_gettime/pthread_create fixes, crt1 with the malloc replacement table, ps4_link_mesa,
# ps4_add_eboot). The sysroot (libc++ 21, the libc overlay, zlib, ...) and Crema's RADV come from SMW's PS4 SDK.
#
#   . ~/ps4tc/env.sh    # OPENORBIS, PS4_SDK, PS4_SYSROOT, PS4_SMW and clang-21 & co. on PATH
#   cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=tools/ps4/cmake/ps4-mk9.cmake ...
foreach(_v OPENORBIS PS4_SDK PS4_SMW)
    if(NOT DEFINED ${_v} AND DEFINED ENV{${_v}})
        set(${_v} $ENV{${_v}})
    endif()
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "PS4: ${_v} is not set (docs/ps4/building.md; . ~/ps4tc/env.sh)")
    endif()
endforeach()
if(NOT EXISTS "${PS4_SMW}/toolchain/ps4-smw.cmake")
    message(FATAL_ERROR "PS4: PS4_SMW ('${PS4_SMW}') is not a checkout of github.com/iHaiDeeZ/SMW")
endif()
set(ENV{OPENORBIS} ${OPENORBIS})
set(ENV{OO_PS4_TOOLCHAIN} ${OPENORBIS})
set(ENV{PS4_SYSROOT} ${PS4_SDK}/sysroot)

include(${PS4_SMW}/toolchain/ps4-smw.cmake)

set(REXGLUE_PLATFORM_PS4 ON CACHE BOOL "" FORCE)
set(PS4_MESA_BUILD ${PS4_SDK}/build/mesa CACHE PATH "Mesa PS4 build directory (Crema's RADV)")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PS4_SDK PS4_SMW)

# Jaguar cores (btver2): SSE4.2, AVX, F16C, BMI1; no AVX2 nor FMA. No FMA contraction: the guest's PowerPC rounds
# each multiply and add on its own where the recompiled code asks for it. ps4-love-style.cmake adds -march=btver2 with
# add_compile_options; it is also here so the third-party libraries configured before it get it.
foreach(_lang C CXX ASM)
    string(APPEND CMAKE_${_lang}_FLAGS_INIT " -march=btver2 -ffp-contract=off -I${PS4_SDK}/sysroot/include")
endforeach()
# The kernel's (FreeBSD's) signal numbers and flags in place of the Linux ones in OpenOrbis' headers, in every C and
# C++ file (sdk/include/rex/platform/ps4_signal_abi.h): with the Linux values, SIGUSR1 is the kernel's SIGBUS and
# SIGUSR2 its SIGSYS.
get_filename_component(_ps4_signal_abi "${CMAKE_CURRENT_LIST_DIR}/../../../sdk/include/rex/platform/ps4_signal_abi.h"
                       ABSOLUTE)
foreach(_lang C CXX)
    string(APPEND CMAKE_${_lang}_FLAGS_INIT " -include ${_ps4_signal_abi}")
endforeach()

# SMW's eboot set-up: the top-level CMakeLists includes it right after its project(), once the languages are enabled
# (it needs the compilers and edits CMAKE_EXE_LINKER_FLAGS, which only exists from then on):
#   if(PS4_LOVE_STYLE) include(${PS4_LOVE_STYLE}) endif()
set(PS4_LOVE_STYLE ${PS4_SMW}/toolchain/ps4-love-style.cmake)
# Program authority ID of eboot.bin: SMW's, under which its RADV + VideoOut eboot runs on consoles (scripts/
# configure-smw.sh; ps4-love-style.cmake's own default is RetroArch's, for the system's OpenGL ES).
set(PS4_PAID "0x3800000000000035" CACHE STRING "Program authority ID of eboot.bin")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
