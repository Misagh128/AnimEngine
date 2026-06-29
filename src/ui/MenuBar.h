#pragma once
#include <imgui.h>
#include <functional>
#include <string>

struct MenuCallbacks {
    bool* showOutliner      = nullptr;
    bool* showProperties    = nullptr;
    bool* showLighting      = nullptr;
    bool* showPluginManager = nullptr;

    std::function<void()> onExit;
    std::function<void()> onImport;
    std::function<void()> onDeleteSelected;
    std::function<void()> onSaveScene;
    std::function<void()> onLoadScene;
    std::function<void()> onUndo;
    std::function<void()> onRedo;
    std::function<bool()> canUndo;
    std::function<bool()> canRedo;
    std::function<void()> onRenderImage;
    std::function<void()> onRenderAnimation;
};

class MenuBar {
public:
    MenuCallbacks cb;
    float         lastHeight = 0.0f;

    void draw() {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,     ImVec2(8.0f, 8.0f));
        ImGui::PushStyleColor(ImGuiCol_MenuBarBg,
            ImVec4(0x21/255.f, 0x21/255.f, 0x21/255.f, 1.0f));

        if (!ImGui::BeginMainMenuBar()) {
            ImGui::PopStyleColor(); ImGui::PopStyleVar(2); return;
        }
        lastHeight = ImGui::GetWindowHeight();

        // ── File ──────────────────────────────────────────────────────────────
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Import Model..."))
                if (cb.onImport) cb.onImport();
            ImGui::Separator();
            if (ImGui::MenuItem("Save Scene..."))
                if (cb.onSaveScene) cb.onSaveScene();
            if (ImGui::MenuItem("Load Scene..."))
                if (cb.onLoadScene) cb.onLoadScene();
            ImGui::Separator();
            if (ImGui::MenuItem("Exit"))
                if (cb.onExit) cb.onExit();
            ImGui::EndMenu();
        }

        // ── Edit ──────────────────────────────────────────────────────────────
        if (ImGui::BeginMenu("Edit")) {
            bool undoOk = cb.canUndo && cb.canUndo();
            bool redoOk = cb.canRedo && cb.canRedo();
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, undoOk))
                if (cb.onUndo) cb.onUndo();
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, redoOk))
                if (cb.onRedo) cb.onRedo();
            ImGui::Separator();
            if (ImGui::MenuItem("Delete Selected", "Del"))
                if (cb.onDeleteSelected) cb.onDeleteSelected();
            ImGui::EndMenu();
        }

        // ── Render ────────────────────────────────────────────────────────────
        if (ImGui::BeginMenu("Render")) {
            if (ImGui::MenuItem("Render Image"))
                if (cb.onRenderImage) cb.onRenderImage();
            if (ImGui::MenuItem("Render Animation")) {
                ImGui::EndMenu();
                ImGui::EndMainMenuBar();
                ImGui::PopStyleColor(); ImGui::PopStyleVar(2);
                m_showAnimComingSoon = true;
                return;
            }
            ImGui::EndMenu();
        }

        // ── Plugins ───────────────────────────────────────────────────────────
        if (ImGui::BeginMenu("Plugins")) {
            if (cb.showPluginManager)
                if (ImGui::MenuItem("Plugin Manager..."))
                    *cb.showPluginManager = true;
            ImGui::EndMenu();
        }

        // ── Window ────────────────────────────────────────────────────────────
        if (ImGui::BeginMenu("Window")) {
            if (cb.showOutliner)   ImGui::MenuItem("Outliner",   nullptr, cb.showOutliner);
            if (cb.showProperties) ImGui::MenuItem("Properties", nullptr, cb.showProperties);
            if (cb.showLighting)   ImGui::MenuItem("Lighting",   nullptr, cb.showLighting);
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
        ImGui::PopStyleColor(); ImGui::PopStyleVar(2);

        // ── "Coming Soon" modal ───────────────────────────────────────────────
        if (m_showAnimComingSoon)
            ImGui::OpenPopup("##anim_coming_soon");

        ImGui::SetNextWindowSize(ImVec2(300, 100), ImGuiCond_Always);
        ImGui::SetNextWindowPos(
            ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f,
                   ImGui::GetIO().DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal("##anim_coming_soon", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize)) {
            ImGui::Spacing();
            ImGui::SetCursorPosX((300 - ImGui::CalcTextSize("Render Animation").x) * 0.5f);
            ImGui::Text("Render Animation");
            ImGui::Spacing();
            ImGui::SetCursorPosX((300 - ImGui::CalcTextSize("Coming Soon").x) * 0.5f);
            ImGui::TextDisabled("Coming Soon");
            ImGui::Spacing();
            ImGui::SetCursorPosX((300 - 80) * 0.5f);
            if (ImGui::Button("OK", ImVec2(80, 0))) {
                m_showAnimComingSoon = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

private:
    bool m_showAnimComingSoon = false;
};
