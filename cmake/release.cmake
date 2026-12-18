# The game's version and a release's stamp (scripts/release.sh, docs/release.md). Every build knows
# its version (src/build_info.hpp); a release is stamped too with its commit and day.
# Included by cmake/game.cmake after the openmkb target is made.

# the game's version: bump it by hand
set(OPENMKB_GAME_VERSION 0.2.0)
set(OPENMKB_COMMIT "" CACHE STRING "The commit a release is built from")
set(OPENMKB_BUILD_DATE "" CACHE STRING "The day a release is built")
foreach(stamp OPENMKB_COMMIT OPENMKB_BUILD_DATE)
    if(NOT ${stamp} MATCHES "^[A-Za-z0-9._+-]*$")
        message(FATAL_ERROR "${stamp} takes letters, digits and ._+- only")
    endif()
endforeach()
# written only when it changes, so a new stamp rebuilds build_info.cpp alone
set(stamp_header "")
foreach(stamp OPENMKB_GAME_VERSION OPENMKB_COMMIT OPENMKB_BUILD_DATE)
    string(APPEND stamp_header "#define ${stamp} \"${${stamp}}\"\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/stamp/build_stamp.h" CONTENT "${stamp_header}")
target_sources(openmkb PRIVATE src/build_info.cpp src/window_icon.cpp)
target_include_directories(openmkb PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/stamp")

if(WIN32)
    # the icon and version in the file's properties, and a manifest: UTF-8 as the code page, so a
    # path through a user folder named in any language opens with the plain char APIs
    enable_language(RC)
    target_sources(openmkb PRIVATE cmake/windows/openmkb.rc)
    set_property(SOURCE cmake/windows/openmkb.rc APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/windows/openmkb.manifest"
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/release/icon/openmkb.ico"
        "${CMAKE_CURRENT_BINARY_DIR}/stamp/build_stamp.h")
    # 8 MB of stack for the main thread and every thread it starts, as Linux gives them
    if(MSVC)
        target_link_options(openmkb PRIVATE /STACK:8388608)
    else()
        target_link_options(openmkb PRIVATE -Wl,--stack,8388608)
    endif()
endif()


if(OPENMKB_RELEASE AND MINGW)
    # no console window behind the game's
    target_link_options(openmkb PRIVATE -mwindows)
endif()

if(MINGW)
    # vulkan-1.dll is only there with Vulkan drivers, so it is loaded late, on the first Vulkan call,
    # after main has looked for it (vulkan_loader_present): a machine without it gets the game's own
    # plain message instead of the system's missing-DLL box (as Mans In My House's cmake/mingw.cmake)
    target_link_options(openmkb PRIVATE -Wl,--delayload=vulkan-1.dll)
    target_link_libraries(openmkb PRIVATE delayimp)

    # one executable needing nothing but Windows: libc++ and libunwind linked in (every library is
    # static on Windows, platform.cmake)
    target_link_options(openmkb PRIVATE -static)
endif()
