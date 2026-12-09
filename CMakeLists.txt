cmake_minimum_required(VERSION 3.20)
# The version is 0.<number of commits>, worked out at every build by the
# kit's cmake/version.cmake.
project(CardTable LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

option(CARDTABLE_HEADLESS "Build only the games and the tests (no SDL)" OFF)
set(TABLETOP_HEADLESS ${CARDTABLE_HEADLESS} CACHE BOOL "" FORCE)
set(TABLETOP_KIT_TESTS OFF CACHE BOOL "" FORCE)
# Shared code (git submodule): run `git submodule update --init` after cloning.
add_subdirectory(kit)

# ---- The games: no SDL, deterministic, tested -------------------------------
file(GLOB CARDTABLE_GAME_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_SOURCE_DIR}/src/games/*.cpp
  ${CMAKE_SOURCE_DIR}/src/families/*/*.cpp)
add_library(cardtablecore STATIC
  src/cards/card.cpp
  src/cards/match.cpp
  src/cards/table.cpp
  ${CARDTABLE_GAME_SOURCES}
)
target_include_directories(cardtablecore PUBLIC src)
target_link_libraries(cardtablecore PUBLIC tabletop::core)
# No fused multiply-add: any float scoring in computer players rounds the
# same on x86 and PowerPC, so they make the same moves everywhere.
target_compile_options(cardtablecore PRIVATE -Wall -Wextra -ffp-contract=off)

# ---- Tests --------------------------------------------------------------------
# Each game's rule checks are in tests/games/<id>.cpp (compiled straight into
# the test program, so their self-registration is kept).
file(GLOB CARDTABLE_GAME_TESTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/games/*.cpp)
add_executable(cardtabletests tests/core_tests.cpp tests/soak.cpp ${CARDTABLE_GAME_TESTS})
target_link_libraries(cardtabletests PRIVATE cardtablecore)
target_include_directories(cardtabletests PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_options(cardtabletests PRIVATE -Wall -Wextra)
if(NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_test(NAME core COMMAND cardtabletests)
endif()

# ---- The program ----------------------------------------------------------------
if(NOT CARDTABLE_HEADLESS)
  file(GLOB CARDTABLE_UI_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/ui/*.cpp)
  add_executable(cardtable src/main.cpp ${CARDTABLE_UI_SOURCES})
  target_link_libraries(cardtable PRIVATE cardtablecore tabletop::ui)
  target_compile_options(cardtable PRIVATE -Wall -Wextra)
  # The program is CardTable.exe on Windows, CardTable on AmigaOS and
  # cardtable on Linux.
  if(WIN32 OR AMIGAOS4)
    set_target_properties(cardtable PROPERTIES OUTPUT_NAME CardTable)
  endif()

  set(CARDTABLE_MAJOR 0)
  set(CARDTABLE_BUILD_NUMBER "" CACHE STRING "Commit count, when git can't be run")
  set(CARDTABLE_BUILD_DATE "" CACHE STRING "Last commit date (DD.MM.YYYY), when git can't be run")
  find_package(Git QUIET)
  set(version_h ${CMAKE_BINARY_DIR}/generated/version.h)
  add_custom_target(cardtable_version
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${version_h} -DPREFIX=CARDTABLE "-DNAME=Card Table"
            -DMAJOR=${CARDTABLE_MAJOR} "-DGIT=${GIT_EXECUTABLE}" -DFALLBACK_COUNT=${CARDTABLE_BUILD_NUMBER}
            -DFALLBACK_DATE=${CARDTABLE_BUILD_DATE} -P ${TABLETOP_KIT_DIR}/cmake/version.cmake
    BYPRODUCTS ${version_h}
    COMMENT "Version from the commit count"
    VERBATIM)
  add_dependencies(cardtable cardtable_version)
  target_include_directories(cardtable PRIVATE ${CMAKE_BINARY_DIR}/generated)
  if(WIN32)
    set_target_properties(cardtable PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release>)
  endif()
  if(AMIGAOS4)
    target_compile_definitions(cardtable PRIVATE CARDTABLE_AMIGAOS4=1)
  endif()
  # assets/ next to the program: the kit's fonts, the card art, the rules.
  add_custom_command(TARGET cardtable POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${TABLETOP_KIT_DIR}/assets $<TARGET_FILE_DIR:cardtable>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:cardtable>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/docs/rules $<TARGET_FILE_DIR:cardtable>/assets/rules)
endif()
