include(FetchContent)

# Zstandard, static: reading .rvz disc images, and packing snapshots for the network (src/net/pack.cpp)
foreach(part PROGRAMS TESTS SHARED DICTBUILDER)
    set(ZSTD_BUILD_${part} OFF CACHE BOOL "" FORCE)
endforeach()
set(ZSTD_BUILD_COMPRESSION ON CACHE BOOL "" FORCE)
set(ZSTD_LEGACY_SUPPORT OFF CACHE BOOL "" FORCE)
set(ZSTD_MULTITHREAD_SUPPORT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zstd
    URL https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz
    URL_HASH SHA256=eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3
    DOWNLOAD_EXTRACT_TIMESTAMP ON SOURCE_SUBDIR build/cmake)
FetchContent_MakeAvailable(zstd)

# The part with no window: the disc reader, the formats, the stages and the deterministic world.
# Every .cpp in these folders is built; a new file needs no line here.
file(GLOB openmkb_world_sources CONFIGURE_DEPENDS
    src/math/*.cpp src/disc/*.cpp src/formats/*.cpp src/stage/*.cpp src/world/*.cpp)
add_library(openmkb_world STATIC ${openmkb_world_sources})
target_include_directories(openmkb_world PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(openmkb_world PRIVATE libzstd_static)
if(NOT MSVC)
    target_compile_options(openmkb_world PRIVATE -Wall -Wextra)
endif()

# sim_hash.hpp: which simulation this build has, all of it, for the netcode's same-build check
# (cmake/sim_hash.cmake). stage_hash.hpp: only stage play, which replays and the boards go by
# (cmake/stage_files.cmake, cmake/stage_hash.cmake)
file(GLOB openmkb_world_headers CONFIGURE_DEPENDS
    src/math/*.hpp src/disc/*.hpp src/formats/*.hpp src/stage/*.hpp src/world/*.hpp)
set(openmkb_sim_files ${openmkb_world_sources} ${openmkb_world_headers})
list(SORT openmkb_sim_files)
set(openmkb_sim_hash "${CMAKE_CURRENT_BINARY_DIR}/generated/sim_hash.hpp")
add_custom_command(OUTPUT "${openmkb_sim_hash}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${openmkb_sim_hash}" "-DFILES=${openmkb_sim_files}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/sim_hash.cmake"
    DEPENDS ${openmkb_sim_files} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/sim_hash.cmake" VERBATIM)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_files.cmake")
openmkb_stage_files("${CMAKE_CURRENT_SOURCE_DIR}" openmkb_stage_play_files)
set(openmkb_stage_hash "${CMAKE_CURRENT_BINARY_DIR}/generated/stage_hash.hpp")
add_custom_command(OUTPUT "${openmkb_stage_hash}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${openmkb_stage_hash}" "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_hash.cmake"
    DEPENDS ${openmkb_stage_play_files} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_hash.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_files.cmake" VERBATIM)
add_custom_target(openmkb_sim_hash DEPENDS "${openmkb_sim_hash}" "${openmkb_stage_hash}")
add_dependencies(openmkb_world openmkb_sim_hash)
target_include_directories(openmkb_world PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")

# the scoreboards' server plays replays again with this (server/boards)
add_executable(openmkb_replay server/boards/replay_check.cpp)
target_link_libraries(openmkb_replay PRIVATE openmkb_world)
