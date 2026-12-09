# The game: window, renderer, input, sound, network. Every .cpp in these folders is built; a new
# file needs no line here.
include(cmake/platform.cmake)
include(cmake/deps.cmake)
if(MINGW)
    include(cmake/mingw.cmake)
endif()
file(GLOB openmkb_sources CONFIGURE_DEPENDS
    src/*.cpp src/view/*.cpp src/render/*.cpp src/audio/*.cpp src/input/*.cpp src/net/*.cpp
    src/screens/*.cpp src/report/*.cpp)
add_executable(openmkb ${openmkb_sources})
target_link_libraries(openmkb PRIVATE openmkb_world gubsy::engine SDL3::SDL3 libzstd_static)
if(NOT MSVC)
    target_compile_options(openmkb PRIVATE -Wall -Wextra)
endif()
include(cmake/renderer.cmake)
include(cmake/release.cmake)

# Bug reports (src/report): where they go is OPENMKB_REPORT_URL, empty in the public source; with
# none nothing is sent. Without libcurl the rest still builds and a report waits in the outbox.
set(OPENMKB_REPORT_URL "" CACHE STRING "Where bug reports go (https://...); empty: none, nothing sent")
if(NOT OPENMKB_REPORT_URL MATCHES "^(https?://[A-Za-z0-9._:/-]+)?$")
    message(FATAL_ERROR "OPENMKB_REPORT_URL is an http(s) address or empty")
endif()
# the address in one file, so a new one rebuilds only that
set_property(SOURCE src/report/report_send.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    OPENMKB_REPORT_URL="${OPENMKB_REPORT_URL}")
find_package(CURL QUIET)
if(WIN32 AND NOT CURL_FOUND)
    include(cmake/curl_windows.cmake)
    target_link_libraries(openmkb PRIVATE CURL::libcurl)
elseif(CURL_FOUND)
    target_link_libraries(openmkb PRIVATE CURL::libcurl)
else()
    message(STATUS "libcurl not found: no bug reports and no online rooms in this build")
    target_compile_definitions(openmkb PRIVATE OPENMKB_NO_CURL=1)
endif()

# online play (src/net): JSON from Gubsy's third_party, rooms over libcurl (below), Windows sockets
target_include_directories(openmkb SYSTEM PRIVATE "${gubsy_SOURCE_DIR}/third_party")
if(WIN32)
    target_link_libraries(openmkb PRIVATE ws2_32)
endif()
include(cmake/netsoak.cmake)
