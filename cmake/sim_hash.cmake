# Writes OUT: sim_hash, the first 16 hex digits of a SHA-256 over every file of the deterministic part
# (FILES, in order). Two builds with the same one play a replay the same; the scoreboards keep each
# its own boards. Run by the build (world.cmake) whenever one of them changes.
set(all "")
foreach(file IN LISTS FILES)
    file(SHA256 "${file}" one)
    string(APPEND all "${one}")
endforeach()
string(SHA256 hash "${all}")
string(SUBSTRING "${hash}" 0 16 hash)
set(text "#pragma once\n// written by cmake/sim_hash.cmake\ninline constexpr const char* sim_hash = \"${hash}\";\n")
if(EXISTS "${OUT}")
    file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL text)
    file(WRITE "${OUT}" "${text}")
endif()
