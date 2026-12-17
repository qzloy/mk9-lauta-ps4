#==========================================================
# rexglue_ps4.cmake - PS4 (OpenOrbis + clang 21), mk9-lauta (2026-12-17)
#
# Requires tools/ps4/cmake/ps4-mk9.cmake (OPENORBIS, PS4_SYSROOT, PS4_MESA_BUILD).
#
#   rex::radv   Crema's RADV (Mesa's Vulkan driver on the PS4 GPU), linked statically into the eboot
#==========================================================
include_guard(GLOBAL)

if(NOT DEFINED PS4_MESA_BUILD OR NOT EXISTS "${PS4_MESA_BUILD}/src/amd/vulkan/libvulkan_radeon.a")
    message(FATAL_ERROR "PS4: no RADV build under PS4_MESA_BUILD ('${PS4_MESA_BUILD}'): point PS4_SDK at SMW's PS4 SDK")
endif()

if(NOT TARGET rex::radv)
    add_library(rexglue_ps4_radv INTERFACE)
    add_library(rex::radv ALIAS rexglue_ps4_radv)
    # Every static archive of the Mesa build the driver needs, in one group (they reference each other).
    file(GLOB_RECURSE _ps4_mesa_libs "${PS4_MESA_BUILD}/src/*.a")
    list(REMOVE_ITEM _ps4_mesa_libs "${PS4_MESA_BUILD}/src/amd/vulkan/libvulkan_radeon.a")
    target_link_libraries(rexglue_ps4_radv INTERFACE
        "-Wl,--start-group"
        "${PS4_MESA_BUILD}/src/amd/vulkan/libvulkan_radeon.a"
        ${_ps4_mesa_libs}
        "${PS4_SYSROOT}/lib/libzstd.a" "${PS4_SYSROOT}/lib/libz.a"
        "-Wl,--end-group")
endif()
