#pragma once
#include "../ui/UIHelpers.h"
#include <imgui.h>
#include <nfd.h>
#include <string>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include "PluginManager.h"
#include "EngineContext.h"

namespace fs = std::filesystem;

// ─── PluginManagerWindow ──────────────────────────────────────────────────────
// ImGui window for browsing, enabling/disabling, reloading, and loading
// new dynamic plugins at runtime — without restarting the engine.

class PluginManagerWindow {
public:
    bool open = false;

    void draw(PluginManager& pm, EngineContext& ctx) {
        if (!open) return;

        ImGui::SetNextWindowSize(ImVec2(680, 480), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Plugin Manager", &open, ImGuiWindowFlags_NoDocking)) {
            ImGui::End();
            return;
        }

        // ── header ────────────────────────────────────────────────────────────
        ImGui::TextDisabled("%d plugin(s) loaded", pm.count());
        ImGui::SameLine();

        float rightX = ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX();
        float addW   = 110.0f;
        float loadW  = 140.0f;
        float gap    = 6.0f;
        ImGui::SetCursorPosX(rightX - addW - gap - loadW);

        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.2f, 0.5f, 0.25f, 0.9f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.65f, 0.35f, 1.0f));
        if (ImGui::Button("Add Plugin", ImVec2(addW, 0)))
            _addPluginFromFolder(pm, ctx);
        ImGui::PopStyleColor(2);

        ImGui::SameLine(0, gap);
        if (ImGui::Button("Load .dll/.so ...", ImVec2(loadW, 0)))
            m_showLoadPath = !m_showLoadPath;

        // ── manual path input ─────────────────────────────────────────────────
        if (m_showLoadPath) {
            ImGui::SetNextItemWidth(-80.0f);
            ImGui::InputText("##loadpath", m_loadBuf, sizeof(m_loadBuf));
            ImGui::SameLine();
            if (ImGui::Button("Load", ImVec2(70, 0))) {
                if (strlen(m_loadBuf) > 0 && pm.loadDynamic(m_loadBuf)) {
                    pm.initPending(ctx);
                    m_loadBuf[0]   = '\0';
                    m_showLoadPath = false;
                }
            }
        }

        ImGui::Separator();

        // ── search ────────────────────────────────────────────────────────────
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##search", "Search plugins...",
                                 m_searchBuf, sizeof(m_searchBuf));
        ImGui::Spacing();

        // ── plugin list ───────────────────────────────────────────────────────
        ImGui::BeginChild("##pluginlist",
            ImVec2(0, ImGui::GetContentRegionAvail().y - 40.0f), false);

        std::string query = _toLower(m_searchBuf);
        bool any = false;
        for (auto& entry : pm.entriesMut()) {
            IPlugin* p = entry.get();
            if (!query.empty()) {
                if (_toLower(p->name()).find(query)        == std::string::npos &&
                    _toLower(p->description()).find(query) == std::string::npos)
                    continue;
            }
            any = true;
            _drawRow(entry, pm, ctx);
            ImGui::Separator();
        }
        if (!any)
            ImGui::TextDisabled("  No plugins match \"%s\"", m_searchBuf);

        ImGui::EndChild();

        // ── footer ────────────────────────────────────────────────────────────
        ImGui::Separator();
        ImGui::TextDisabled("[S] = Static (compiled in)   "
                            "[D] = Dynamic (runtime loaded)");
        ImGui::End();
    }

private:
    char m_searchBuf[128] = "";
    char m_loadBuf[512]   = "";
    bool m_showLoadPath   = false;

    void _drawRow(PluginEntry& entry, PluginManager& pm, EngineContext& ctx) {
        IPlugin* p = entry.get();
        ImGui::PushID(p->name().c_str());

        UIHelpers::pushCheckboxStyle();
        ImGui::Checkbox("##en", &p->enabled);
        UIHelpers::popCheckboxStyle();
        ImGui::SameLine();

        if (entry.isDynamic())
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.5f, 1.0f), "[D]");
        else
            ImGui::TextColored(ImVec4(0.5f, 0.7f, 1.0f, 1.0f), "[S]");
        ImGui::SameLine();

        if (p->enabled) ImGui::TextUnformatted(p->name().c_str());
        else            ImGui::TextDisabled("%s", p->name().c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("v%s", p->version().c_str());

        if (entry.isDynamic()) {
            ImGui::SameLine(ImGui::GetWindowWidth() - 140.0f);
            if (ImGui::SmallButton("Reload")) {
                std::string n = p->name();
                pm.reload(n, ctx);
                ImGui::PopID();
                return;
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.6f, 0.1f, 0.1f, 0.8f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
            bool doUnload = ImGui::SmallButton("Unload");
            ImGui::PopStyleColor(2);
            if (doUnload) {
                std::string n = p->name();
                pm.unload(n, ctx);
                ImGui::PopID();
                return;
            }
        }

        if (!p->description().empty()) {
            ImGui::Indent(22.0f);
            ImGui::TextDisabled("%s", p->description().c_str());
            ImGui::Unindent(22.0f);
        }
        if (!p->author().empty()) {
            ImGui::Indent(22.0f);
            ImGui::TextDisabled("by %s", p->author().c_str());
            ImGui::Unindent(22.0f);
        }

        ImGui::Spacing();
        ImGui::PopID();
    }

    // Copy a plugin folder → plugins/dynamic, then look for a pre-built .dll
    void _addPluginFromFolder(PluginManager& pm, EngineContext& ctx) {
        nfdchar_t* outPath = nullptr;
        if (NFD_PickFolder(&outPath, nullptr) != NFD_OKAY || !outPath) return;

        fs::path src(outPath);
        NFD_FreePath(outPath);

        bool hasSrc   = fs::exists(src / "plugin.cpp");
        bool hasCMake = fs::exists(src / "CMakeLists.txt");
        if (!hasSrc || !hasCMake) {
            std::cerr << "[PluginMgr] Invalid plugin folder: " << src.string()
                      << "\n  Expected plugin.cpp + CMakeLists.txt\n";
            return;
        }

        fs::path dst = fs::path("plugins") / "dynamic" / src.filename();
        if (fs::exists(dst)) {
            std::cerr << "[PluginMgr] Plugin already exists: " << dst.string() << "\n";
            return;
        }

        try {
            fs::copy(src, dst, fs::copy_options::recursive);
            std::cout << "[PluginMgr] Plugin copied: "
                      << src.filename().string() << " → " << dst.string() << "\n";
        } catch (const std::exception& e) {
            std::cerr << "[PluginMgr] Copy failed: " << e.what() << "\n";
            return;
        }

        // Look for a pre-compiled .dll alongside plugin.cpp
        bool loaded = false;
        for (auto& f : fs::directory_iterator(dst)) {
            auto ext = f.path().extension().string();
            if (ext == ".dll" || ext == ".so" || ext == ".dylib") {
                if (pm.loadDynamic(f.path().string())) {
                    pm.initPending(ctx);
                    loaded = true;
                    std::cout << "[PluginMgr] Loaded: "
                              << f.path().filename().string() << "\n";
                }
                break;
            }
        }
        if (!loaded) {
            std::cerr << "[PluginMgr] No compiled .dll found in: " << dst.string()
                      << "\n  Build the plugin and place the .dll inside the folder.\n";
        }
    }

    static std::string _toLower(const std::string& s) {
        std::string r = s;
        std::transform(r.begin(), r.end(), r.begin(),
            [](unsigned char c){ return std::tolower(c); });
        return r;
    }
};
