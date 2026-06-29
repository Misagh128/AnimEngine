# Dynamic Plugins

Dynamic plugins are shared libraries (.dll on Windows, .so on Linux) that can be
**loaded and unloaded at runtime** without restarting AnimEngine.

## How to load a plugin

1. Build the plugin (see per-plugin CMakeLists.txt)
2. Place the resulting .dll next to AnimEngine.exe or in the plugins/ folder
3. In AnimEngine: open **Plugin Manager** (Help menu or toolbar)
4. Click **"Load .dll/.so ..."** and browse to the compiled .dll
5. The plugin loads instantly — no restart needed

## Writing a new plugin

Create a folder with two files:

### plugin.cpp
```cpp
#include "../../../src/plugin-core/IPlugin.h"
#include "../../../src/plugin-core/EngineContext.h"
#include <imgui.h>

class MyPlugin : public IPlugin {
public:
    std::string name()        const override { return "My Plugin"; }
    std::string version()     const override { return "1.0.0"; }
    std::string description() const override { return "Does something cool"; }

    PluginCapability capabilities() const override {
        return PluginCapability::UI;
    }

    void onInit    (EngineContext& ctx) override { /* setup */ }
    void onShutdown(EngineContext& ctx) override { /* cleanup */ }
    void onRenderUI(EngineContext& ctx) override {
        ImGui::Begin("My Plugin");
        ImGui::Text("Hello from plugin!");
        ImGui::End();
    }
};

extern "C" IPlugin* createPlugin()            { return new MyPlugin(); }
extern "C" void     destroyPlugin(IPlugin* p) { delete p; }
```

### CMakeLists.txt
```cmake
cmake_minimum_required(VERSION 3.16)
project(my_plugin)
set(CMAKE_CXX_STANDARD 17)

find_package(imgui REQUIRED)
find_package(glm   REQUIRED)

add_library(my_plugin SHARED plugin.cpp)
target_include_directories(my_plugin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/plugin-core
)
target_link_libraries(my_plugin PRIVATE imgui::imgui glm::glm)
set_target_properties(my_plugin PROPERTIES PREFIX "")
```

## Available EngineContext members

| Member | Type | Description |
|--------|------|-------------|
| `ctx.scene` | `SceneManager*` | Full scene access (add/delete/find objects) |
| `ctx.camera` | `Camera*` | Editor camera |
| `ctx.lighting` | `LightingData*` | Sun + ambient settings |
| `ctx.viewport` | `ViewportInfo*` | Viewport position and size |
| `ctx.deltaTime` | `float` | Frame delta time in seconds |
| `ctx.totalTime` | `float` | Total elapsed time in seconds |
| `ctx.camActive` | `bool` | True when fly camera is active |
| `ctx.shadingMode` | `ViewportShadingMode` | Current viewport shading mode |
| `ctx.selectedNode()` | `SceneNode*` | Currently selected object (can be null) |
