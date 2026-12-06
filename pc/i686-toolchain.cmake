# 32-bit MinGW-w64, unpacked under tools/toolchain (not on PATH).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
get_filename_component(TC ${CMAKE_CURRENT_LIST_DIR}/../tools/toolchain/mingw32 ABSOLUTE)
set(CMAKE_C_COMPILER ${TC}/bin/gcc.exe)
set(CMAKE_RC_COMPILER ${TC}/bin/windres.exe)
