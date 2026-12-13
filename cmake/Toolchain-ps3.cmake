# CMake toolchain file for PlayStation 3 homebrew (PSL1GHT, Cell PPU)
#
# Usage:
#   cmake .. -DCMAKE_TOOLCHAIN_FILE=../cmake/Toolchain-ps3.cmake -DSERVER_ONLY=ON
#
# Needs the ps3toolchain installed and PS3DEV set (e.g. export PS3DEV=$HOME/ps3dev)

if(NOT DEFINED ENV{PS3DEV})
    message(FATAL_ERROR "PS3DEV is not set, export PS3DEV=<path to ps3dev>")
endif()
set(PS3DEV $ENV{PS3DEV})
# ppu-gcc reads PSL1GHT itself when linking, so it must be set in the shell
# that runs make, not only here
if(NOT DEFINED ENV{PSL1GHT})
    message(FATAL_ERROR "PSL1GHT is not set, export PSL1GHT=${PS3DEV}")
endif()

# The PS3 has no operating system CMake knows about, so "Generic" (bare metal)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR ppc64)
set(PS3 TRUE)

set(CMAKE_C_COMPILER ${PS3DEV}/ppu/bin/ppu-gcc)
set(CMAKE_CXX_COMPILER ${PS3DEV}/ppu/bin/ppu-g++)
set(CMAKE_FIND_ROOT_PATH ${PS3DEV}/ppu ${PS3DEV}/portlibs/ppu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# Compiler test programs cannot link without the PS3 startup code, so only
# check that they compile
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Same CPU flags PSL1GHT uses (MACHDEP in $PS3DEV/ppu_rules), plus the PSL1GHT
# and portlibs headers and the ps3/compat stand-ins for missing headers
set(PS3_STK_COMPAT "${CMAKE_CURRENT_LIST_DIR}/../ps3/compat")
set(PS3_FLAGS "-mcpu=cell -mhard-float -fmodulo-sched -ffunction-sections -fdata-sections")
set(PS3_INCLUDES "-I${PS3_STK_COMPAT} -I${PS3DEV}/ppu/include -I${PS3DEV}/ppu/include/simdmath -I${PS3DEV}/portlibs/ppu/include")
set(CMAKE_C_FLAGS_INIT "${PS3_FLAGS} ${PS3_INCLUDES}")
set(CMAKE_CXX_FLAGS_INIT "${PS3_FLAGS} ${PS3_INCLUDES}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-L${PS3DEV}/ppu/lib -L${PS3DEV}/portlibs/ppu/lib -Wl,--gc-sections")

# pkg-config must only see PS3 libraries, never the ones from this PC
set(ENV{PKG_CONFIG_DIR} "")
set(ENV{PKG_CONFIG_LIBDIR} "${PS3DEV}/portlibs/ppu/lib/pkgconfig")
set(ENV{PKG_CONFIG_SYSROOT_DIR} "")
