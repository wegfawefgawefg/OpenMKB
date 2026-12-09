cmake_minimum_required(VERSION 3.20)
project(openmkb LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# the world's floats round the same on every machine (AGENTS.md "Simulation"): no fused
# multiply-adds but the ones written out
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()

# the headless world alone, without SDL or Vulkan
option(OPENMKB_SIM_ONLY "Build only the world and its tools" OFF)
include(cmake/world.cmake)
if(NOT OPENMKB_SIM_ONLY)
    include(cmake/game.cmake)
endif()
