# The renderer's Vulkan, and its shaders compiled into the game (build/shaders/*.spv.h).
find_package(Vulkan REQUIRED)
# apt glslang-tools, brew glslang, or the Vulkan SDK
find_program(GLSLANG NAMES glslangValidator glslang HINTS "$ENV{VULKAN_SDK}/bin" "$ENV{VULKAN_SDK}/Bin")
if(NOT GLSLANG)
    message(FATAL_ERROR "No GLSL compiler: install glslangValidator (glslang)")
endif()
set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders")
set(shader_out "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${shader_out}")
foreach(shader model.vert model.frag sprite.vert sprite.frag quad.vert quad.frag)
    string(REPLACE "." "_" name "${shader}")
    add_custom_command(OUTPUT "${shader_out}/${shader}.spv.h"
        COMMAND "${GLSLANG}" -V --quiet --target-env vulkan1.1 "-I${shader_dir}" --vn "${name}_spv"
            "${shader_dir}/${shader}" -o "${shader_out}/${shader}.spv.h"
        DEPENDS "${shader_dir}/${shader}" "${shader_dir}/frame.glsl" VERBATIM)
    target_sources(openmkb PRIVATE "${shader_out}/${shader}.spv.h")
endforeach()
# quad.frag again, for a depth copy of many samples a pixel
add_custom_command(OUTPUT "${shader_out}/quad_samples.frag.spv.h"
    COMMAND "${GLSLANG}" -V --quiet --target-env vulkan1.1 -S frag -DMANY_SAMPLES "-I${shader_dir}"
        --vn quad_samples_frag_spv "${shader_dir}/quad.frag" -o "${shader_out}/quad_samples.frag.spv.h"
    DEPENDS "${shader_dir}/quad.frag" "${shader_dir}/frame.glsl" VERBATIM)
target_sources(openmkb PRIVATE "${shader_out}/quad_samples.frag.spv.h")
target_include_directories(openmkb PRIVATE "${shader_out}")
target_link_libraries(openmkb PRIVATE Vulkan::Vulkan)
if(NOT MSVC)
    # Vulkan's structs are started from their sType alone
    file(GLOB openmkb_render_sources CONFIGURE_DEPENDS src/render/*.cpp)
    set_source_files_properties(${openmkb_render_sources} PROPERTIES COMPILE_OPTIONS
        -Wno-missing-field-initializers)
endif()
