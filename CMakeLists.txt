cmake_minimum_required(VERSION 3.18)
project(UniversalEngine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SDL2 sources are downloaded by the CI workflow; gradle passes the path.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDL2_SOURCE_PATH} SDL2-build)

file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

# Shaders are compiled to SPIR-V with glslc from the NDK and included into C++
find_program(GLSLC glslc HINTS ${ANDROID_NDK}/shader-tools/linux-x86_64 REQUIRED)

file(GLOB SHADER_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shaders/*.comp)
set(SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_DIR})

foreach(shader ${SHADER_SOURCES})
    get_filename_component(name ${shader} NAME)
    set(output ${SHADER_DIR}/${name}.inc)

    add_custom_command(
        OUTPUT ${output}
        COMMAND ${GLSLC} ${shader} -mfmt=num -o ${output}
        DEPENDS ${shader}
    )

    list(APPEND SHADER_OUTPUTS ${output})
endforeach()

# SDL's Java side loads a library named "main"
add_library(main SHARED ${CMAKE_SOURCE_DIR}/main.cpp ${ENGINE_SOURCES} ${SHADER_OUTPUTS})

target_include_directories(main PRIVATE ${CMAKE_SOURCE_DIR}/src ${SHADER_DIR})
target_link_libraries(main PRIVATE SDL2main SDL2 vulkan android log)
