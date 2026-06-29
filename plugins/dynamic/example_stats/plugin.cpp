// ─── Example Dynamic Plugin: Stats Overlay ────────────────────────────────────
//
// Build (Windows/MSVC):
//   cmake -B build -DCMAKE_TOOLCHAIN_FILE=[vcpkg]/scripts/buildsystems/vcpkg.cmake
//   cmake --build build --config Release
//
// The resulting .dll goes in the plugins/ folder next to AnimEngine.exe.
// Load it at runtime via Plugin Manager → "Load .dll/.so ..."

// Include path: plugin-core now lives in src/plugin-core
#include "../../../src/plugin-core/IPlugin.h"
#include "../../../src/plugin-core/EngineContext.h"
#include "../../../src/core/SceneManager.h"
#include "../../../src/scene/SceneNode.h"
#include <imgui.h>
#include <string>

class StatsOverlayPlugin : public IPlugin {
public:
    std::string name()        const override { return "Stats Overlay"; }
    std::string version()     const override { return "1.0.0"; }
    std::string description() const override { return "Shows live engine stats in the viewport"; }
    std::string author()      const override { return "AnimEngine"; }

    PluginCapability capabilities() const override {
        return PluginCapability::UI | PluginCapability::SceneRead;
    }

    void onInit    (EngineContext&) override {}
    void onShutdown(EngineContext&) override {}

    void onRenderUI(EngineContext& ctx) override {
        if (!ctx.scene || !ctx.viewport) return;

        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration    |
            ImGuiWindowFlags_AlwaysAutoResize|
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav           |
            ImGuiWindowFlags_NoMove;

        ImVec2 pos(ctx.viewport->x + ctx.viewport->w - 10.0f,
                   ctx.viewport->y + 40.0f);
        ImGui::SetNextWindowPos(pos, ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.6f);

        if (ImGui::Begin("##stats_overlay", nullptr, flags)) {
            ImGui::Text("Objects:  %d",   (int)ctx.scene->objects().size());
            ImGui::Text("Time:     %.1f s", ctx.totalTime);
            ImGui::Text("dT:       %.2f ms", ctx.deltaTime * 1000.0f);

            SceneNode* sel = ctx.selectedNode();
            if (sel) {
                ImGui::Separator();
                ImGui::TextColored(ImVec4(0.4f,0.8f,1.0f,1.0f), "Sel: %s", sel->name.c_str());
                ImGui::Text("  pos (%.1f, %.1f, %.1f)",
                    sel->position.x, sel->position.y, sel->position.z);

            }
        }
        ImGui::End();
    }
};

extern "C" IPlugin* createPlugin()            { return new StatsOverlayPlugin(); }
extern "C" void     destroyPlugin(IPlugin* p) { delete p; }
