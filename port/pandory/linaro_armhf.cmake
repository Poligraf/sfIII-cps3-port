# Toolchain file: Pandory DX (RK3128, Cortex-A7, hard-float) with the Linaro GCC 6.3.1 of the toolchain checkout.
#   -DSFN_PANDORY_SDK=/opt/pandorydx   (default below)
if(NOT SFN_PANDORY_SDK)
    set(SFN_PANDORY_SDK /opt/pandorydx)
endif()
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(_TC ${SFN_PANDORY_SDK}/existing_toolchain_gcc_6.3.1_linaro)
set(CMAKE_C_COMPILER ${_TC}/bin/arm-linux-gnueabihf-gcc)
set(CMAKE_AR ${_TC}/bin/arm-linux-gnueabihf-gcc-ar CACHE FILEPATH "")
set(CMAKE_RANLIB ${_TC}/bin/arm-linux-gnueabihf-gcc-ranlib CACHE FILEPATH "")
set(CMAKE_NM ${_TC}/bin/arm-linux-gnueabihf-nm CACHE FILEPATH "")
set(CMAKE_STRIP ${_TC}/bin/arm-linux-gnueabihf-strip CACHE FILEPATH "")
set(CMAKE_FIND_ROOT_PATH ${_TC}/arm-linux-gnueabihf/libc)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# Cortex-A7 tuning, but armv7-a (no hardware divide) so x/0 and x%0 go through divzero_arm.c: the playbook's
# -mcpu=cortex-a7 would emit sdiv, where x%0 gives x instead of the 0 the arcade's compiler returned.
# -fno-common: cps3_hw.c defines symbols at offsets of tentative definitions.
set(CMAKE_C_FLAGS_INIT "-march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-common")
set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG" CACHE STRING "")
set(CMAKE_SKIP_RPATH TRUE)
