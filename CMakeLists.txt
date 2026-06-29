cmake_minimum_required(VERSION 3.16)
project(AnimEngine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(GLM_ENABLE_EXPERIMENTAL)

# ── Output directories ─────────────────────────────────────────────────────────
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ── Dependencies (vcpkg) ───────────────────────────────────────────────────────
find_package(OpenGL        REQUIRED)
find_package(GLEW          REQUIRED)
find_package(glfw3         REQUIRED)
find_package(glm           REQUIRED)
find_package(assimp        REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(nfd           REQUIRED)
find_package(imgui         REQUIRED)
find_package(imguizmo      REQUIRED)

# ── Engine sources ─────────────────────────────────────────────────────────────
# GLOB_RECURSE picks up all .cpp under src/ and external/stb/
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    src/*.cpp
    external/stb/stb_impl.cpp   # stb single-header implementations
)

add_executable(AnimEngine ${ENGINE_SOURCES})

target_include_directories(AnimEngine PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/plugin-core
    ${CMAKE_SOURCE_DIR}/external            # for icons/IconsFontAwesome6.h
    ${CMAKE_SOURCE_DIR}/external/stb        # for stb_image.h, stb_image_write.h
)

target_link_libraries(AnimEngine PRIVATE
    OpenGL::GL
    GLEW::GLEW
    glfw
    glm::glm
    assimp::assimp
    nlohmann_json::nlohmann_json
    nfd::nfd
    imgui::imgui
    imguizmo::imguizmo
    ${CMAKE_DL_LIBS}
)

# ── Windows: copy runtime DLLs next to exe ────────────────────────────────────
if(WIN32)
    add_custom_command(TARGET AnimEngine POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:AnimEngine>
            $<TARGET_FILE_DIR:AnimEngine>
        COMMAND_EXPAND_LISTS
        COMMENT "Copying runtime DLLs"
    )
endif()

# ── Dynamic plugins ────────────────────────────────────────────────────────────
set(DYNAMIC_PLUGINS example_stats)

foreach(plugin ${DYNAMIC_PLUGINS})
    set(PLUGIN_DIR ${CMAKE_SOURCE_DIR}/plugins/dynamic/${plugin})
    file(GLOB PLUGIN_SOURCES CONFIGURE_DEPENDS ${PLUGIN_DIR}/*.cpp)
    if(PLUGIN_SOURCES)
        add_library(plugin_${plugin}_dyn SHARED ${PLUGIN_SOURCES})
        target_include_directories(plugin_${plugin}_dyn PRIVATE
            ${CMAKE_SOURCE_DIR}/src
            ${CMAKE_SOURCE_DIR}/src/plugin-core
            ${CMAKE_SOURCE_DIR}/external/stb
        )
        target_compile_definitions(plugin_${plugin}_dyn PRIVATE GLM_ENABLE_EXPERIMENTAL)
        target_link_libraries(plugin_${plugin}_dyn PRIVATE
            imgui::imgui glm::glm GLEW::GLEW)
        set_target_properties(plugin_${plugin}_dyn PROPERTIES
            PREFIX ""
            OUTPUT_NAME "${plugin}"
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/plugins
        )
        add_custom_command(TARGET plugin_${plugin}_dyn POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:plugin_${plugin}_dyn>
                ${CMAKE_BINARY_DIR}/bin/$<CONFIG>/plugins/${plugin}.dll
            COMMENT "Deploying ${plugin}.dll to bin/plugins/"
        )
    endif()
endforeach()

# ── Post-build: copy shaders and assets ───────────────────────────────────────
add_custom_command(TARGET AnimEngine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/src/shaders
        $<TARGET_FILE_DIR:AnimEngine>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:AnimEngine>/assets
    # Copy FA icon font — place in assets/icons/ (primary path used by UI.h)
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/external/icons
        $<TARGET_FILE_DIR:AnimEngine>/assets/icons
    # Also copy ttf to assets/fonts/ (fallback path)
    COMMAND ${CMAKE_COMMAND} -E make_directory
        $<TARGET_FILE_DIR:AnimEngine>/assets/fonts
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/external/icons/fa-solid-900.ttf
        $<TARGET_FILE_DIR:AnimEngine>/assets/fonts/fa-solid-900.ttf
    COMMENT "Copying shaders and assets"
)
