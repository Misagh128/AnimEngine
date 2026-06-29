#pragma once
#include <imgui.h>
#include <nfd.h>
#include <vector>
#include <cstring>
#include "scene/SceneNode.h"
#include "renderer/MaterialLibrary.h"
#include "ui/properties/TransformPanel.h"
#include "ui/properties/MaterialPanel.h"
#include "ui/properties/LightPropertiesPanel.h"
#include "ui/properties/CameraPropertiesPanel.h"
#include "ui/properties/WorldPanel.h"
#include "ui/properties/SettingsTab.h"
#include "ui/properties/OutputTab.h"
#include "renderer/RenderOutput.h"
#include "renderer/WorldData.h"
#include "../../external/icons/IconsFontAwesome6.h"

class PropertiesPanel {
public:
    std::vector<PendingTextureLoad> pendingLoads;
    WorldData*   world      = nullptr;
    SettingsTab  settings;
    RenderOutput renderOutput;
    OutputTab    outputTab;

    PropertiesPanel() { materialPanel.pendingLoads = &pendingLoads; }

    void setLibrary(MaterialLibrary* lib) { materialPanel.library = lib; }

    void processPendingLoads() {
        for (auto& pl : pendingLoads) pl.target->load(pl.path);
        pendingLoads.clear();
    }

    void draw(std::vector<SceneNode>& objects, int selectedIndex) {
        ImGui::Begin("Properties");

        bool hasSelection = (selectedIndex >= 0 && selectedIndex < (int)objects.size());

        if (hasSelection) {
            auto& obj = objects[selectedIndex];
            // ── Name input ────────────────────────────────────────────────────
            static char nameBuf[256];
            static int  lastSel = -1;
            if (lastSel != selectedIndex) {
                strncpy(nameBuf, obj.name.c_str(), sizeof(nameBuf)-1);
                nameBuf[sizeof(nameBuf)-1] = 0;
                lastSel = selectedIndex;
            }
            ImGui::PushStyleColor(ImGuiCol_FrameBg,       ImVec4(0.18f,0.18f,0.17f,1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.851f,0.467f,0.341f,0.25f));
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputText("##objname", nameBuf, sizeof(nameBuf),
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
                if (strlen(nameBuf) > 0) obj.name = nameBuf;
            ImGui::PopStyleColor(2);
            if (!ImGui::IsItemActive() && lastSel == selectedIndex)
                if (strlen(nameBuf) > 0 && obj.name != nameBuf) obj.name = nameBuf;
            ImGui::Spacing();
        }

        // ── Tab bar — always visible ───────────────────────────────────────────
        if (!ImGui::BeginTabBar("##PropTabs")) { ImGui::End(); return; }

        if (hasSelection) {
            auto& obj = objects[selectedIndex];
            if      (obj.type == NodeType::Mesh)      _meshTabs(obj);
            else if (obj.type == NodeType::PointLight) _lightTabs(obj);
            else if (obj.type == NodeType::Camera)     _cameraTabs(obj);
        } else {
            _noSelTabs();
        }

        _worldTab();
        _outputTab();
        _settingsTab();

        ImGui::EndTabBar();
        ImGui::End();
    }

private:
    TransformPanel        transformPanel;
    MaterialPanel         materialPanel;
    LightPropertiesPanel  lightPropsPanel;
    CameraPropertiesPanel cameraPropsPanel;
    WorldPanel            worldPanel;

    // Icons — returned as functions to avoid MSVC constexpr + string concat issues
    static const char* I_TRANSFORM() { return ICON_FA_ARROWS_UP_DOWN_LEFT_RIGHT "##ti"; }
    static const char* I_MATERIAL()  { return ICON_FA_DROPLET                   "##mi"; }
    static const char* I_LIGHT()     { return ICON_FA_BOLT                      "##li"; }
    static const char* I_CAMERA()    { return ICON_FA_CAMERA                    "##ci"; }
    static const char* I_WORLD()     { return ICON_FA_EARTH_AMERICAS             "##wi"; }
    static const char* I_SETTINGS()  { return ICON_FA_SLIDERS                   "##si"; }
    static const char* I_OUTPUT()    { return ICON_FA_FILM                      "##oi"; }

    void _tip(const char* text) {
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("%s", text);
    }

    void _noSelTabs() {
        if (ImGui::BeginTabItem(I_TRANSFORM())) { _tip("Transform");
            ImGui::Spacing(); ImGui::TextDisabled("No object selected");
            ImGui::EndTabItem(); } else _tip("Transform");
        if (ImGui::BeginTabItem(I_MATERIAL()))  { _tip("Material");
            ImGui::Spacing(); ImGui::TextDisabled("No object selected");
            ImGui::EndTabItem(); } else _tip("Material");
    }

    void _meshTabs(SceneNode& obj) {
        if (ImGui::BeginTabItem(I_TRANSFORM())) { _tip("Transform");
            transformPanel.drawMesh(obj);  ImGui::EndTabItem(); } else _tip("Transform");
        if (ImGui::BeginTabItem(I_MATERIAL()))  { _tip("Material");
            materialPanel.draw(obj);       ImGui::EndTabItem(); } else _tip("Material");
    }

    void _lightTabs(SceneNode& obj) {
        if (ImGui::BeginTabItem(I_TRANSFORM())) { _tip("Transform");
            transformPanel.drawLight(obj); ImGui::EndTabItem(); } else _tip("Transform");
        if (ImGui::BeginTabItem(I_LIGHT()))     { _tip("Light");
            lightPropsPanel.draw(obj);     ImGui::EndTabItem(); } else _tip("Light");
    }

    void _cameraTabs(SceneNode& obj) {
        if (ImGui::BeginTabItem(I_TRANSFORM())) { _tip("Transform");
            transformPanel.drawCamera(obj);  ImGui::EndTabItem(); } else _tip("Transform");
        if (ImGui::BeginTabItem(I_CAMERA()))    { _tip("Camera");
            cameraPropsPanel.draw(obj);      ImGui::EndTabItem(); } else _tip("Camera");
    }

    void _worldTab() {
        if (!world) return;
        if (ImGui::BeginTabItem(I_WORLD())) { _tip("World");
            worldPanel.draw(*world); ImGui::EndTabItem(); } else _tip("World");
    }

    void _outputTab() {
        if (ImGui::BeginTabItem(I_OUTPUT())) { _tip("Output");
            outputTab.draw(renderOutput); ImGui::EndTabItem(); } else _tip("Output");
    }

    void _settingsTab() {
        if (ImGui::BeginTabItem(I_SETTINGS())) { _tip("Settings");
            settings.draw(); ImGui::EndTabItem(); } else _tip("Settings");
    }
};
