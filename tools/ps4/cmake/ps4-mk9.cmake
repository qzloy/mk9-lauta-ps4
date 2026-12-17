# mk9-lauta (2026-12-17): PS4 toolchain (docs/ps4/building.md).
#
# PacBrew's OpenOrbis (CRT, musl C library, libkernel and Sce* stubs, link.x, create-fself, PkgTool) with clang 21 and
# libc++ 21 instead of its clang 12, as SMW does (github.com/iHaiDeeZ/SMW, toolchain/ps4-love-modern.cmake): the SDK
# is C++23. The sysroot is SMW's PS4 SDK (libc++ 21, the libc overlay with FreeBSD values for musl's headers, zlib,
# zstd, ...) and Crema's RADV (Mesa's Vulkan driver for the PS4 GPU) sits in its build/mesa.
#
#   cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=tools/ps4/cmake/ps4-mk9.cmake \
#         -DOPENORBIS=<pacbrew>/opt/pacbrew/ps4/openorbis -DPS4_SDK=<smw-ps4-sdk> -DPS4_LLVM=<LLVM 21 prefix> ...
foreach(_v OPENORBIS PS4_SDK PS4_LLVM)
    if(NOT DEFINED ${_v} AND DEFINED ENV{${_v}})
        set(${_v} $ENV{${_v}})
    endif()
endforeach()
if(NOT DEFINED OPENORBIS)
    set(OPENORBIS /opt/pacbrew/ps4/openorbis)
endif()
if(NOT DEFINED PS4_SDK)
    set(PS4_SDK $ENV{HOME}/smw-ps4-sdk)
endif()
set(ENV{OPENORBIS} ${OPENORBIS})
set(ENV{OO_PS4_TOOLCHAIN} ${OPENORBIS})
include(${OPENORBIS}/cmake/ps4.cmake)

set(PS4_SYSROOT ${PS4_SDK}/sysroot)
set(PS4_MESA_BUILD ${PS4_SDK}/build/mesa)
set(REXGLUE_PLATFORM_PS4 ON CACHE BOOL "" FORCE)
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OPENORBIS PS4_SDK PS4_LLVM)

if(DEFINED PS4_LLVM)
    set(_hint HINTS ${PS4_LLVM}/bin NO_DEFAULT_PATH)
endif()
find_program(PS4_CLANG NAMES clang-21 clang ${_hint} REQUIRED)
find_program(PS4_CLANGXX NAMES clang++-21 clang++ ${_hint} REQUIRED)
set(CMAKE_C_COMPILER ${PS4_CLANG} CACHE PATH "" FORCE)
set(CMAKE_CXX_COMPILER ${PS4_CLANGXX} CACHE PATH "" FORCE)
set(CMAKE_ASM_COMPILER ${PS4_CLANG} CACHE PATH "" FORCE)
if(DEFINED PS4_LLVM)
    set(CMAKE_AR ${PS4_LLVM}/bin/llvm-ar CACHE PATH "" FORCE)
    set(CMAKE_RANLIB ${PS4_LLVM}/bin/llvm-ranlib CACHE PATH "" FORCE)
    set(CMAKE_LINKER ${PS4_LLVM}/bin/ld.lld CACHE PATH "" FORCE)
endif()

# Jaguar cores (btver2): SSE4.2, AVX, F16C, BMI1; no AVX2 nor FMA. No FMA contraction: the guest's PowerPC rounds
# each multiply and add on its own where the recompiled code asks for it.
set(_ps4_flags
  "-target x86_64-pc-freebsd12-elf -march=btver2 -ffp-contract=off \
   -D_GNU_SOURCE -D__PS4__ -D__OPENORBIS__ -D__ORBIS__ -DPS4 -D__BSD_VISIBLE -D_BSD_SOURCE \
   -fPIC -funwind-tables \
   -isysroot ${OPENORBIS} -isystem ${PS4_SYSROOT}/libc-overlay -isystem ${OPENORBIS}/include \
   -I${PS4_SYSROOT}/include")
set(CMAKE_ASM_FLAGS_INIT "${_ps4_flags}")
set(CMAKE_C_FLAGS_INIT "${_ps4_flags}")
set(CMAKE_CXX_FLAGS_INIT "-nostdinc++ -isystem ${PS4_SYSROOT}/include/c++/v1 ${_ps4_flags}")

# ld.lld directly (ps4.cmake's link flags), with the OpenOrbis CRT around the objects.
set(CMAKE_C_LINK_EXECUTABLE
    "<CMAKE_LINKER> <CMAKE_C_LINK_FLAGS> <LINK_FLAGS> ${OPENORBIS}/lib/crt1.o <OBJECTS> -o <TARGET> <LINK_LIBRARIES>")
set(CMAKE_CXX_LINK_EXECUTABLE
    "<CMAKE_LINKER> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> ${OPENORBIS}/lib/crt1.o <OBJECTS> -o <TARGET> <LINK_LIBRARIES>")
set(CMAKE_C_STANDARD_LIBRARIES
    "-L${PS4_SYSROOT}/lib --start-group -lkernel -lc -lSceLibcInternal ${OPENORBIS}/lib/libclang_rt.builtins-x86_64.a --end-group")
set(CMAKE_CXX_STANDARD_LIBRARIES
    "${PS4_SYSROOT}/lib/libc++.a ${PS4_SYSROOT}/lib/libc++abi.a ${OPENORBIS}/lib/libunwind.a ${CMAKE_C_STANDARD_LIBRARIES}")

list(PREPEND CMAKE_FIND_ROOT_PATH ${PS4_SYSROOT})
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
