# Pandory DX build of the SDL front end (included by the top level CMakeLists.txt when SFN_PANDORY is ON).
#   cmake -S . -B build/pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake -DSFN_PANDORY=ON \
#         -DSFN_PANDORY_SDK=/opt/pandorydx -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/pandory
if(NOT SFN_PANDORY_SDK)
    set(SFN_PANDORY_SDK /opt/pandorydx)
endif()
set(SFN_SDL2_INCLUDE "" CACHE PATH "SDL 2.0.7 headers (the folder that holds SDL.h)")
if(NOT SFN_SDL2_INCLUDE)
    set(SFN_SDL2_INCLUDE ${SFN_PANDORY_SDK}/ports/.cache/inc207/SDL2)
endif()
if(NOT EXISTS ${SFN_SDL2_INCLUDE}/SDL.h)
    message(FATAL_ERROR "SDL 2.0.7 headers not found in ${SFN_SDL2_INCLUDE}: pass -DSFN_SDL2_INCLUDE=<folder with SDL.h> "
            "(the SDL2-2.0.7 source's include folder: https://libsdl.org/release/SDL2-2.0.7.tar.gz)")
endif()
# zlib.h: the Linaro sysroot has none; the device's libz.so.1 (1.2.11) is linked
set(SFN_ZLIB_INCLUDE "" CACHE PATH "zlib 1.2.x headers (zlib.h, zconf.h)")
if(NOT SFN_ZLIB_INCLUDE)
    set(SFN_ZLIB_INCLUDE ${SFN_PANDORY_SDK}/ports/.cache/zlib-inc)
endif()
if(NOT EXISTS ${SFN_ZLIB_INCLUDE}/zlib.h)
    message(FATAL_ERROR "zlib.h not found in ${SFN_ZLIB_INCLUDE}: pass -DSFN_ZLIB_INCLUDE=<folder with zlib.h and zconf.h> (zlib 1.2.11)")
endif()
set(SFN_PANDORY_LIBS ${SFN_PANDORY_SDK}/libraries_from_pandoradx)
if(NOT EXISTS ${SFN_PANDORY_LIBS}/libSDL2-2.0.so.0)
    message(FATAL_ERROR "the device's libSDL2-2.0.so.0 is not in ${SFN_PANDORY_LIBS}")
endif()

add_executable(sfn
    ${CPS3_SOURCES}
    ${PORT}/cps3/cps3_romset.c
    ${PORT}/cps3/cps3_region.c
    ${PORT}/sys/coro_arm.c
    ${PORT}/sys/divzero_arm.c
    ${PORT}/pandory/render_pool.c
    ${PORT}/pandory/vblank.c
    ${PORT}/sdl/main_sdl.c)
target_compile_definitions(sfn PRIVATE SFN_PANDORY=1)
# coro_swap is a naked assembler function: profile counters inserted into it break the stack switch (PGO generate build)
if(SFN_PGO STREQUAL "generate")
    set_source_files_properties(${PORT}/sys/coro_arm.c PROPERTIES COMPILE_OPTIONS "-fno-profile-arcs;-fno-profile-values")
endif()
target_include_directories(sfn PRIVATE ${SFN_SDL2_INCLUDE} ${SFN_ZLIB_INCLUDE} ${PORT}/pandory)
# the device's own libraries: linking against them proves every SDL function used exists there
target_link_libraries(sfn PRIVATE sfn_game ${SFN_PANDORY_LIBS}/libSDL2-2.0.so.0 ${SFN_PANDORY_LIBS}/libz.so.1 m pthread dl)
target_link_options(sfn PRIVATE -Wl,-rpath-link,${SFN_PANDORY_LIBS} -Wl,--allow-shlib-undefined)
# division by zero returns 0, as on the arcade (divzero_arm.c)
foreach(fn __aeabi_idiv __aeabi_uidiv __aeabi_idivmod __aeabi_uidivmod)
    target_link_options(sfn PRIVATE "-Wl,--wrap=${fn}")
endforeach()
set(SYM_PREFIX "")

# Test build for the button test (tests/buttons_test.sh): scripted key events through the game's own input path and a
# per-frame print of the game's input words. Never packaged.
option(SFN_PANDORY_TEST "Pandory test build: scripted keys, per-frame game state" OFF)
if(SFN_PANDORY_TEST)
    target_sources(sfn PRIVATE ${PORT}/pandory/test_probe.c ${PORT}/pandory/tests/video_ref.c)
    # the upstream renderer, compiled a second time under other names, to compare the strip renderer with (tests/video_diff_test.sh)
    set_source_files_properties(${PORT}/pandory/tests/video_ref.c PROPERTIES
        COMPILE_DEFINITIONS "cps3_video_render=ref_cps3_video_render;cps3_video_size=ref_cps3_video_size")
    target_compile_definitions(sfn PRIVATE SFN_TEST=1)
    set_source_files_properties(${PORT}/pandory/test_probe.c PROPERTIES
        COMPILE_OPTIONS "-include;${PORT}/include/port_prefix.h;-w;-fpermissive")
    target_include_directories(sfn PRIVATE ${GAME}/include ${PORT}/include)
    target_compile_definitions(sfn PRIVATE HOST_PORT=1 HOST_LITTLE_ENDIAN=1)
endif()
