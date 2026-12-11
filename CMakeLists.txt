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
# A program that checks every text drawn stays in its box (--audit DIR; docs/text-audit.md).
option(CARDTABLE_TEXT_AUDIT "Build the program with the text audit" OFF)
set(TABLETOP_HEADLESS ${CARDTABLE_HEADLESS} CACHE BOOL "" FORCE)
set(TABLETOP_KIT_TESTS OFF CACHE BOOL "" FORCE)
# On Windows SDL 3 and the C++ runtime are linked into CardTable.exe, so the
# program folder holds nothing but the program (and its folders). SDL is
# built from its release source for this, without the system iconv: SDL's own
# character conversion is used, so no LGPL library is linked in. To build
# offline, set FETCHCONTENT_SOURCE_DIR_SDL3 to an unpacked SDL3-3.4.20.
if(WIN32 AND NOT CARDTABLE_HEADLESS AND NOT TARGET SDL3::SDL3)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_SYSTEM_ICONV OFF CACHE BOOL "" FORCE)
  set(SDL_LIBICONV OFF CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
    URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(SDL3)
endif()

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
# The games and the tests are always optimised, even in a Debug build: the
# tests play thousands of games with searching computer players, many
# times faster at -O2. Debug builds keep the standard library's range
# checks (they found an out-of-range read the release build hid).
set(CARDTABLE_FAST "$<$<CONFIG:Debug>:-O2>" "$<$<CONFIG:Debug>:-D_GLIBCXX_ASSERTIONS>")
target_compile_options(cardtablecore PRIVATE ${CARDTABLE_FAST})

# ---- Tests --------------------------------------------------------------------
# Each game's rule checks are in tests/games/<id>.cpp (compiled straight into
# the test program, so their self-registration is kept).
file(GLOB CARDTABLE_GAME_TESTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/games/*.cpp)
add_executable(cardtabletests tests/core_tests.cpp tests/soak.cpp ${CARDTABLE_GAME_TESTS})
target_link_libraries(cardtabletests PRIVATE cardtablecore)
# The tests play the games on every processor at once (one thread on AmigaOS).
if(NOT AMIGAOS4)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads REQUIRED)
  target_link_libraries(cardtabletests PRIVATE Threads::Threads)
endif()
target_include_directories(cardtabletests PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_options(cardtabletests PRIVATE -Wall -Wextra ${CARDTABLE_FAST})
if(NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_test(NAME core COMMAND cardtabletests)
endif()

# ---- The program ----------------------------------------------------------------
if(NOT CARDTABLE_HEADLESS)
  file(GLOB CARDTABLE_UI_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/ui/*.cpp)
  add_executable(cardtable src/main.cpp ${CARDTABLE_UI_SOURCES})
  # The program gets a folder of its own in the build: CardTable/ holds the
  # program, its icon (Linux, AmigaOS) and its assets folder; the saves and
  # settings folders are made there when it first runs.
  set(CARDTABLE_PROGDIR ${CMAKE_BINARY_DIR}/CardTable)
  set_target_properties(cardtable PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CARDTABLE_PROGDIR})
  foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${cfg} CFG)
    set_target_properties(cardtable PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${CFG} ${CARDTABLE_PROGDIR})
  endforeach()
  target_link_libraries(cardtable PRIVATE cardtablecore tabletop::ui)
  target_compile_options(cardtable PRIVATE -Wall -Wextra)
  if(CARDTABLE_TEXT_AUDIT)
    target_compile_definitions(cardtable PRIVATE CARDTABLE_TEXT_AUDIT)
  endif()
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
    # The icon (packaging/windows/icon.ico, from tools/art/make_icon.py) is
    # built into the program; everything else is linked in statically.
    enable_language(RC)
    target_sources(cardtable PRIVATE packaging/windows/cardtable.rc)
    target_link_options(cardtable PRIVATE -static)
  endif()
  if(AMIGAOS4)
    target_compile_definitions(cardtable PRIVATE CARDTABLE_AMIGAOS4=1)
  endif()
  # assets/ next to the program: the kit's fonts, the card art, the rules;
  # and the program's icon file where the system uses one.
  if(AMIGAOS4)
    add_custom_command(TARGET cardtable POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/packaging/amigaos4/CardTable.info ${CARDTABLE_PROGDIR}/CardTable.info)
  elseif(NOT WIN32)
    add_custom_command(TARGET cardtable POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/packaging/linux/cardtable.png ${CARDTABLE_PROGDIR}/cardtable.png)
  endif()
  add_custom_command(TARGET cardtable POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${TABLETOP_KIT_DIR}/assets $<TARGET_FILE_DIR:cardtable>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:cardtable>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/docs/rules $<TARGET_FILE_DIR:cardtable>/assets/rules)
endif()
