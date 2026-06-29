cmake_minimum_required(VERSION 3.16)
project(example_stats)
set(CMAKE_CXX_STANDARD 17)
add_compile_definitions(GLM_ENABLE_EXPERIMENTAL)

find_package(GLEW  REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm   REQUIRED)
find_package(imgui REQUIRED)

add_library(example_stats SHARED plugin.cpp)

# plugin-core is now in src/plugin-core
target_include_directories(example_stats PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/plugin-core
)
target_compile_definitions(example_stats PRIVATE GLM_ENABLE_EXPERIMENTAL)
target_link_libraries(example_stats PRIVATE imgui::imgui glm::glm GLEW::GLEW glfw)
set_target_properties(example_stats PROPERTIES PREFIX "")
