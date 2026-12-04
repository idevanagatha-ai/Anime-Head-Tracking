cmake_minimum_required(VERSION 3.22)
project(anime-head-privacy-filter VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(AHPF_BUILD_PLUGIN "Build the OBS plugin (needs libobs)" ON)
option(AHPF_BUILD_TESTS "Build unit tests" ON)
set(OBS_SOURCE_DIR "" CACHE PATH "obs-studio source directory")

if(MSVC)
  add_compile_options(/W3 /utf-8 /permissive-)
else()
  add_compile_options(-Wall -Wextra)
endif()

find_package(Threads REQUIRED)

add_library(ahpf-core STATIC
  src/settings.cpp
  src/censor-math.cpp
  src/privacy-manager.cpp
  src/performance-manager.cpp)
target_include_directories(ahpf-core PUBLIC include)
set_target_properties(ahpf-core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(ahpf-core PUBLIC Threads::Threads)

if(AHPF_BUILD_TESTS)
  enable_testing()
  add_executable(core-tests tests/core-tests.cpp)
  target_link_libraries(core-tests PRIVATE ahpf-core)
  add_test(NAME core-tests COMMAND core-tests)
  # Filter callbacks against a fake libobs (Linux/CI only; needs OBS headers).
  if(NOT WIN32 AND EXISTS "${OBS_SOURCE_DIR}/libobs/obs-module.h")
    set(OBS_RELEASE_CANDIDATE 0)
    set(OBS_BETA 0)
    configure_file("${OBS_SOURCE_DIR}/libobs/obsconfig.h.in" "${CMAKE_BINARY_DIR}/obsconfig/obsconfig.h")
    add_executable(filter-tests
      tests/obs-harness/filter-tests.cpp tests/obs-harness/fake-obs.cpp
      src/plugin-main.cpp src/anime-filter.cpp src/censor-engine.cpp)
    target_compile_definitions(filter-tests PRIVATE AHPF_VERSION="${PROJECT_VERSION}")
    target_include_directories(filter-tests SYSTEM PRIVATE "${OBS_SOURCE_DIR}/libobs" "${CMAKE_BINARY_DIR}/obsconfig")
    target_link_libraries(filter-tests PRIVATE ahpf-core)
    add_test(NAME filter-tests COMMAND filter-tests)
  endif()
endif()

if(AHPF_BUILD_PLUGIN)
  # OBS_SOURCE_DIR: obs-studio source checkout of the SAME version as the
  # installed OBS. OBS_LIB: import library obs.lib (scripts/build.ps1 makes it
  # from the installed obs.dll).
  set(OBS_LIB "" CACHE FILEPATH "libobs import library")
  if(NOT EXISTS "${OBS_SOURCE_DIR}/libobs/obs-module.h")
    message(FATAL_ERROR "Set OBS_SOURCE_DIR to an obs-studio checkout (see docs/INSTALLATION.md)")
  endif()
  if(WIN32 AND NOT EXISTS "${OBS_LIB}")
    message(FATAL_ERROR "Set OBS_LIB to obs.lib (scripts/build.ps1 does this for you)")
  endif()

  set(OBS_RELEASE_CANDIDATE 0)
  set(OBS_BETA 0)
  configure_file("${OBS_SOURCE_DIR}/libobs/obsconfig.h.in" "${CMAKE_BINARY_DIR}/obsconfig/obsconfig.h")

  add_library(anime-head-privacy-filter MODULE
    src/plugin-main.cpp
    src/anime-filter.cpp
    src/censor-engine.cpp)
  set_target_properties(anime-head-privacy-filter PROPERTIES PREFIX "")
  target_compile_definitions(anime-head-privacy-filter PRIVATE AHPF_VERSION="${PROJECT_VERSION}")
  target_include_directories(anime-head-privacy-filter SYSTEM PRIVATE
    "${OBS_SOURCE_DIR}/libobs" "${CMAKE_BINARY_DIR}/obsconfig")
  target_link_libraries(anime-head-privacy-filter PRIVATE ahpf-core)
  if(WIN32)
    target_link_libraries(anime-head-privacy-filter PRIVATE "${OBS_LIB}")
  endif()

  install(TARGETS anime-head-privacy-filter LIBRARY DESTINATION anime-head-privacy-filter)
  install(DIRECTORY data DESTINATION anime-head-privacy-filter)
endif()
