cmake_minimum_required(VERSION 3.20)
project(biotofu C RC)

# biotofu.exe: main.dol's game code and the platform layer. leon.dll and claire.dll: the two RELs.
get_filename_component(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
include(modules.cmake)
set(SDL ${ROOT}/tools/sdl3/SDL3-3.4.22/i686-w64-mingw32 CACHE PATH "SDL3 for i686 MinGW: include, lib and bin")

function(paths out)
  set(r)
  foreach(f ${ARGN})
    list(APPEND r ${ROOT}/src/${f})
  endforeach()
  set(${out} ${r} PARENT_SCOPE)
endfunction()
paths(DOL_SRC ${GAME_DOL})
paths(REL_SRC ${GAME_REL})

# SSE2 rounds each float to single precision like the console, where x87 keeps extra bits. Signed overflow wraps.
add_compile_options(-std=gnu11 -O0 -g -fsigned-char -fwrapv -fno-strict-aliasing -msse2 -mfpmath=sse
  -ffunction-sections -fdata-sections)
# The game code keeps its old-style C: implicit declarations and loose pointer types are allowed, warnings off.
set(GAME_FLAGS -fgnu89-inline -fno-builtin -w -Wno-error=int-conversion -Wno-error=incompatible-pointer-types
  -Wno-error=return-mismatch -Wno-error=implicit-function-declaration -Wno-error=implicit-int)

add_library(game_dol OBJECT ${DOL_SRC})
target_compile_definitions(game_dol PRIVATE PC_PORT DOL)
target_compile_options(game_dol PRIVATE ${GAME_FLAGS})
target_include_directories(game_dol PRIVATE ${ROOT}/include)
set_source_files_properties(${ROOT}/src/game/dol/main.c PROPERTIES COMPILE_DEFINITIONS main=Dol_main)

# The controller library, unchanged. Its queue count is wrapped in hsd/hsd.c.
set(HSD ${ROOT}/libs/sysdolphin)
add_library(hsd_lib OBJECT ${HSD}/src/sysdolphin/baselib/controller.c ${HSD}/src/sysdolphin/baselib/rumble.c
  ${HSD}/src/sysdolphin/baselib/random.c ${HSD}/src/sysdolphin/baselib/hvqm4dec.c
  ${HSD}/src/sysdolphin/baselib/hvqm4adec.c)
target_include_directories(hsd_lib PRIVATE ${HSD}/include ${HSD}/src ${HSD}/src/sysdolphin)
target_compile_options(hsd_lib PRIVATE -w -fno-builtin -fgnu89-inline)
target_compile_definitions(hsd_lib PRIVATE PC_PORT HSD_PadGetRawQueueCount=HSD_PadGetRawQueueCount_lib)

# The sound library. On the console it was built as 1.5.4, some files as 1.5.3.
set(MUSYX ${ROOT}/libs/musyx)
file(GLOB MUSYX_SRC CONFIGURE_DEPENDS ${MUSYX}/src/runtime/*.c ${MUSYX}/src/runtime/*/*.c)
add_library(musyx OBJECT ${MUSYX_SRC})
target_include_directories(musyx PRIVATE ${MUSYX}/include ${MUSYX}/src/runtime)
target_compile_options(musyx PRIVATE -w)
target_compile_definitions(musyx PRIVATE MUSY_TARGET=MUSY_TARGET_PC MUSY_VERSION_MAJOR=1 MUSY_VERSION_MINOR=5
  MUSY_VERSION_PATCH=4)

file(GLOB PC_SRC CONFIGURE_DEPENDS dolphin/*.c gx/*.c hsd/*.c platform/*.c)
add_executable(biotofu $<TARGET_OBJECTS:game_dol> $<TARGET_OBJECTS:hsd_lib> $<TARGET_OBJECTS:musyx> ${PC_SRC} re2_exports.def res/biotofu.rc)
target_compile_definitions(biotofu PRIVATE PC_PORT)
target_compile_options(biotofu PRIVATE -Wall -Wno-unused-function)
target_include_directories(biotofu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${ROOT}/include ${SDL}/include)
set_target_properties(biotofu PROPERTIES ENABLE_EXPORTS ON)
target_link_options(biotofu PRIVATE -static-libgcc -Wl,--gc-sections -Wl,--large-address-aware)
target_link_libraries(biotofu PRIVATE ${SDL}/lib/libSDL3.dll.a opengl32 gdi32)
add_custom_command(TARGET biotofu POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SDL}/bin/SDL3.dll $<TARGET_FILE_DIR:biotofu>)

foreach(m leon claire)
  add_library(${m} SHARED ${REL_SRC} rel_stubs.c)
  set_target_properties(${m} PROPERTIES PREFIX "")
  target_compile_definitions(${m} PRIVATE PC_PORT $<$<STREQUAL:${m},claire>:CLAIRE>)
  target_compile_options(${m} PRIVATE ${GAME_FLAGS})
  target_include_directories(${m} PRIVATE ${ROOT}/include)
  target_link_options(${m} PRIVATE -static-libgcc -Wl,--gc-sections -Wl,--enable-auto-import)
  target_link_libraries(${m} PRIVATE biotofu)
endforeach()
