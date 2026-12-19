#==========================================================
# rexglue_ps4.cmake - PS4 (OpenOrbis + clang 21), mk9-lauta (2026-12-17)
#
# Requires tools/ps4/cmake/ps4-mk9.cmake, which brings SMW's ps4-love-style.cmake (PS4_RUNTIME_SOURCES,
# ps4_link_mesa, ps4_add_eboot) in after the top-level project().
#
#   rexglue_ps4_configure_target(<target> [GPU_PLUGINS xenos])
#       The PS4 entry point, the SDK linked statically (whole archives: the GPU plugin and the backends are only
#       reached through registration tables), Crema's RADV and the system libraries.
#       REXGLUE_PS4_DATA_DIR (default /data/rexglue): the app's folder on the console, for its settings, logs and
#       game files, and for SMW's crash logger's crash.log and boot-trace.log (which SMW itself keeps in /data/SMW).
#   rexglue_ps4_add_eboot(<target>)
#       <build>/<target>_eboot/eboot.bin (fake SELF), for tools/ps4/make-pkg.sh.
#==========================================================
include_guard(GLOBAL)

if(NOT DEFINED PS4_MESA_BUILD OR NOT EXISTS "${PS4_MESA_BUILD}/src/amd/vulkan/libvulkan_radeon.a")
    message(FATAL_ERROR "PS4: no RADV build under PS4_MESA_BUILD ('${PS4_MESA_BUILD}'): point PS4_SDK at SMW's PS4 SDK")
endif()

function(rexglue_ps4_configure_target target_name)
    cmake_parse_arguments(ARG "" "" "GPU_PLUGINS" ${ARGN})
    if(NOT COMMAND ps4_link_mesa OR NOT DEFINED PS4_RUNTIME_SOURCES)
        message(FATAL_ERROR "rexglue_ps4_configure_target: SMW's ps4-love-style.cmake was not included "
                            "(configure with -DCMAKE_TOOLCHAIN_FILE=tools/ps4/cmake/ps4-mk9.cmake)")
    endif()

    if(NOT REXGLUE_PS4_DATA_DIR)
        set(REXGLUE_PS4_DATA_DIR "/data/rexglue")
    endif()
    # SMW's crash logger and sampler write to /data/SMW, which is SMW's own: copies that write to the app's folder.
    set(_runtime_sources)
    foreach(_src IN LISTS PS4_RUNTIME_SOURCES)
        file(READ "${_src}" _text)
        if(NOT _text MATCHES "/data/SMW")
            list(APPEND _runtime_sources "${_src}")
            continue()
        endif()
        string(REPLACE "/data/SMW" "${REXGLUE_PS4_DATA_DIR}" _text "${_text}")
        get_filename_component(_name "${_src}" NAME)
        get_filename_component(_dir "${_src}" DIRECTORY)
        set(_out "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_ps4_runtime/${_name}")
        file(WRITE "${_out}.tmp" "${_text}")
        file(COPY_FILE "${_out}.tmp" "${_out}" ONLY_IF_DIFFERENT)
        file(REMOVE "${_out}.tmp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_src}")
        set_source_files_properties("${_out}" PROPERTIES INCLUDE_DIRECTORIES "${_dir}")
        list(APPEND _runtime_sources "${_out}")
    endforeach()
    if(TARGET rexcore)
        target_compile_definitions(rexcore PRIVATE REX_PS4_DATA_DIR="${REXGLUE_PS4_DATA_DIR}")
    endif()
    set_source_files_properties(${REXGLUE_SHARE_DIR}/windowed_app_main_ps4.cpp PROPERTIES
        COMPILE_DEFINITIONS "REX_PS4_DATA_DIR=\"${REXGLUE_PS4_DATA_DIR}\"")

    target_sources(${target_name} PRIVATE
        ${REXGLUE_SHARE_DIR}/windowed_app_main_ps4.cpp
        ${REXGLUE_SHARE_DIR}/rex_app.cpp
        ${_runtime_sources})
    target_compile_definitions(${target_name} PRIVATE REXGLUE_BUILD_CONFIG="$<CONFIG>")
    target_compile_features(${target_name} PRIVATE cxx_std_23)

    set(_whole "$<TARGET_FILE:rexruntime>")
    set(_libs rexruntime)
    foreach(_plugin IN LISTS ARG_GPU_PLUGINS)
        if(NOT TARGET rexgpu-${_plugin})
            message(FATAL_ERROR "rexglue_ps4_configure_target: unknown GPU plugin '${_plugin}'")
        endif()
        list(APPEND _whole "$<TARGET_FILE:rexgpu-${_plugin}>")
        list(APPEND _libs rexgpu-${_plugin})
    endforeach()
    # ld.lld is called directly (no -Wl,).
    target_link_options(${target_name} PRIVATE --whole-archive ${_whole} --no-whole-archive)
    set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS ${_whole})
    target_link_libraries(${target_name} PRIVATE ${_libs})
    ps4_link_mesa(${target_name})
    # SMW's runtime (port/ps4_netfs.cpp, inert unless a /net path is opened) needs the network share libraries.
    target_link_libraries(${target_name} PRIVATE
        ${PS4_SYSROOT}/lib/libnfs.a ${PS4_SYSROOT}/lib/libsmb2.a ${PS4_SYSROOT}/lib/libzstd.a ${PS4_SYSROOT}/lib/libz.a
        SceSysmodule SceSystemService SceUserService SceVideoOut SceAudioOut ScePad SceNet)

    target_include_directories(${target_name} PRIVATE
        $<TARGET_PROPERTY:imgui,INTERFACE_INCLUDE_DIRECTORIES>)
endfunction()

function(rexglue_ps4_add_eboot target_name)
    ps4_add_eboot(${target_name})
endfunction()
