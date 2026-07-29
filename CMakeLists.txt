cmake_minimum_required(VERSION 3.15)
project(drasm C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(-Wall -Wextra -Wshadow -Wconversion)

# Core library holds every module so both the executable and the unit tests
# can link against it.
add_library(drasm_core STATIC
  src/cli.c
  src/scanner.c
  src/expr.c
  src/symbols.c
  src/opcodes.c
  src/assembler.c
  src/hexout.c
  src/loadcom.c
  src/prnout.c
  src/errors.c
)
target_include_directories(drasm_core PUBLIC include)

add_executable(asm src/main.c)
target_link_libraries(asm PRIVATE drasm_core)

add_executable(load src/load_main.c)
target_link_libraries(load PRIVATE drasm_core)

# --- unit tests -----------------------------------------------------------
enable_testing()
file(GLOB DRASM_UNIT_TESTS CONFIGURE_DEPENDS tests/unit/*.c)
foreach(test_src ${DRASM_UNIT_TESTS})
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src})
  target_link_libraries(${test_name} PRIVATE drasm_core)
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
