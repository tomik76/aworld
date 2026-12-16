cmake_minimum_required(VERSION 3.20)
project(aworld C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(CTest)

find_package(Vulkan REQUIRED)
find_package(Threads REQUIRED)

if(NOT WIN32)
    find_package(XCB REQUIRED)
endif()

# Base framework (Sascha Willems + ImGui + KTX)
file(GLOB BASE_SRC
    "${CMAKE_CURRENT_SOURCE_DIR}/base/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/*.cpp"
)

set(KTX_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/texture.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/hashlist.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/checkheader.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/swap.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/memstream.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/filestream.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/lib/vkloader.c"
)

add_library(base STATIC ${BASE_SRC} ${KTX_SOURCES})
target_include_directories(base PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/base"
    "${CMAKE_CURRENT_SOURCE_DIR}/external"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ktx/other_include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/tinygltf"
)
target_compile_definitions(base PUBLIC
    VK_EXAMPLE_ASSETS_DIR="./assets/"
    VK_EXAMPLE_SHADERS_DIR="./shaders/"
)

if(WIN32)
    target_compile_definitions(base PUBLIC
        VK_USE_PLATFORM_WIN32_KHR
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
    target_link_libraries(base PUBLIC Vulkan::Vulkan Threads::Threads)
else()
    target_compile_definitions(base PUBLIC VK_USE_PLATFORM_XCB_KHR)
    target_include_directories(base PUBLIC ${XCB_INCLUDE_DIRS})
    target_link_libraries(base PUBLIC Vulkan::Vulkan Threads::Threads ${XCB_LIBRARIES})
endif()

# Pure C++20 game & math core (no Vulkan or windowing dependency, runs headlessly in CTest)
file(GLOB_RECURSE CORE_SRC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp"
)
add_library(aworld_core STATIC ${CORE_SRC})
target_include_directories(aworld_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
)
target_compile_definitions(aworld_core PUBLIC
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_ENABLE_EXPERIMENTAL
)
if(MSVC)
    target_compile_options(aworld_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(aworld_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Vulkan application executable
file(GLOB_RECURSE APP_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/app/*.cpp")
if(WIN32)
    add_executable(aworld WIN32 ${APP_SRC})
else()
    add_executable(aworld ${APP_SRC})
endif()
target_link_libraries(aworld PRIVATE base aworld_core)
set_target_properties(aworld PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}"
)

# Shader compilation (GLSL -> SPIR-V)
find_program(GLSLC glslc
    HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
    REQUIRED
)
file(GLOB_RECURSE SHADER_SOURCES
    "${CMAKE_SOURCE_DIR}/shaders/*.vert"
    "${CMAKE_SOURCE_DIR}/shaders/*.frag"
    "${CMAKE_SOURCE_DIR}/shaders/*.comp"
)
set(SPV_SHADERS "")
foreach(SHADER ${SHADER_SOURCES})
    file(RELATIVE_PATH REL "${CMAKE_SOURCE_DIR}/shaders" "${SHADER}")
    set(OUT "${CMAKE_BINARY_DIR}/shaders/${REL}.spv")
    get_filename_component(OUT_DIR "${OUT}" DIRECTORY)
    add_custom_command(
        OUTPUT "${OUT}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${OUT_DIR}"
        COMMAND "${GLSLC}" --target-env=vulkan1.2 "${SHADER}" -o "${OUT}"
        DEPENDS "${SHADER}"
        COMMENT "Compiling shader ${REL}"
    )
    list(APPEND SPV_SHADERS "${OUT}")
endforeach()
add_custom_target(shaders ALL DEPENDS ${SPV_SHADERS})
add_dependencies(aworld shaders)

add_custom_command(TARGET aworld POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "${CMAKE_BINARY_DIR}/assets"
    COMMENT "Copying assets to build directory"
)

# Headless CTest suite
if(BUILD_TESTING)
    file(GLOB_RECURSE TEST_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/tests/*.cpp")
    add_executable(aworld_tests ${TEST_SRC})
    target_link_libraries(aworld_tests PRIVATE aworld_core)
    set_target_properties(aworld_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}"
    )
    add_test(NAME aworld_tests COMMAND aworld_tests)
endif()
