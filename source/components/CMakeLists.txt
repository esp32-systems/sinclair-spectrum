# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The library, as an ESP-IDF component. Its parts are in parts.cmake.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
set(LIBDIR ${CMAKE_CURRENT_LIST_DIR})
if (NOT EXISTS ${LIBDIR}/../shared/environment/library.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${LIBDIR}/../..)
endif()
include(${LIBDIR}/../shared/environment/library.cmake)
if (CMAKE_BUILD_EARLY_EXPANSION)
    return()                                                                        # (ESP-IDF was only asking what it needs.)
endif()
#
#       ESP-IDF turns jump tables off, as they are in flash. Without one, choosing each of the Z80's instructions is a chain
#       of compares. The table is in internal RAM (linker.lf).
#
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/spectrum/src/spectrum_machine.c PROPERTIES
    COMPILE_OPTIONS "-fjump-tables;-ftree-switch-conversion")
#
#       The Spectrum's ROMs are built in, as they are in roms.
#
get_filename_component(ROM_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/../../roms ABSOLUTE)
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/spectrum/src/spectrum_roms.c PROPERTIES
    COMPILE_DEFINITIONS "ROM_DIRECTORY=\"${ROM_DIRECTORY}\"")
#
#       The display has three frame buffers : display_three.c.
#
target_compile_definitions(${COMPONENT_LIB} PRIVATE DSP_THREE_BUFFERS)
