# The owner's libraries: Gubsy (SDL host, input, bindings, settings) and gsexp (s-expression data),
# pinned at the commits Mans In My House and the Phantom Crash port build with. Every pin must be a
# commit pushed to its GitHub remote. SDL is declared first so Gubsy's own older pin is passed over.
include(FetchContent)
set(GSEXP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GSEXP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GUB_MODE consumer CACHE STRING "" FORCE)
set(GUB_BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
set(GUB_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(GUB_ENABLE_LUA_MOD_HOST OFF CACHE BOOL "" FORCE)
set(GUB_ENABLE_STEAM OFF CACHE BOOL "" FORCE)
set(GUB_FETCH_DEPS ON CACHE BOOL "" FORCE)
set(GUB_WARN_AS_ERROR OFF CACHE BOOL "" FORCE) # its own -Werror trips on clang (Windows, the Mac)

FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG 829a65d769d935c4852f8159e964312c0957260a)
FetchContent_Declare(gsexp GIT_REPOSITORY https://github.com/wegfawefgawefg/gsexp.git
    GIT_TAG a095211f2ea61ec3824fdd783f6b8ad5fe099d13)
FetchContent_Declare(gubsy GIT_REPOSITORY https://github.com/wegfawefgawefg/gubsy.git
    GIT_TAG c4d5408c74e61914f3886099db799919a2637696
    PATCH_COMMAND "${CMAKE_COMMAND}" "-DPATCH=${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/gubsy-windows.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/apply_patch.cmake")
FetchContent_MakeAvailable(gsexp gubsy)
