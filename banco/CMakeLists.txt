cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
endif()
project(carrionbench C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(VITA_APP_NAME "Carrion banco")
set(VITA_TITLEID "CRRB00001")
set(VITA_VERSION "01.00")
# TR_DIR: carpeta con el C traducido (work/banco_tr); no va al repositorio
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -mthumb -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffp-contract=off -fno-math-errno")
set_source_files_properties(${TR_DIR}/t0000.c PROPERTIES COMPILE_FLAGS "-fno-strict-aliasing -w")
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
add_executable(carrionbench bench_main.c x64rt.c kernels.c ${TR_DIR}/t0000.c ${TR_DIR}/dispatch_table.c)
target_link_libraries(carrionbench ScePower_stub m)
vita_create_self(eboot.bin carrionbench UNSAFE)
vita_create_vpk(carrionbench.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  FILE ${EXE_PATH} banco_pc.exe)
