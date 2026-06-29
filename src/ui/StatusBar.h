#pragma once
#include <imgui.h>
#include <string>
#include <glm/glm.hpp>
#include "../scene/SceneNode.h"
#include "../core/SceneManager.h"

// ─── StatusBar ────────────────────────────────────────────────────────────────

class StatusBar {
public:
    void draw(const SceneManager& scene, float fps) {
        ImGuiIO& io         = ImGui::GetIO();
        float    barHeight  = 24.0f;
        float    y          = io.DisplaySize.y - barHeight;

        ImGui::SetNextWindowPos(ImVec2(0, y));
        ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, barHeight));
        ImGui::SetNextWindowBgAlpha(1.0f);

        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoInputs     |
            ImGuiWindowFlags_NoMove       |
            ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNav;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 4));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg,
            ImVec4(0.13f, 0.13f, 0.13f, 1.0f));

        ImGui::Begin("##statusbar", nullptr, flags);

        const SceneNode* sel = scene.selected();

        if (sel) {

            const char* typeStr = "Mesh";
            if (sel->type == NodeType::PointLight) typeStr = "Light";
            if (sel->type == NodeType::Camera)     typeStr = "Camera";

            ImGui::TextColored(ImVec4(0.85f, 0.47f, 0.34f, 1.0f),
                "%s", sel->name.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("[%s]", typeStr);
            ImGui::SameLine();
            ImGui::TextDisabled("|");
            ImGui::SameLine();

            // position
            const auto& p = sel->position;
            ImGui::Text("X: %.3f  Y: %.3f  Z: %.3f", p.x, p.y, p.z);

            // locked
            if (sel->locked) {
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(0.85f, 0.45f, 0.35f, 1.0f), "  LOCKED");
            }
        } else {
            ImGui::TextDisabled("No object selected");
        }

        char fpsBuf[32];
        snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", fps);
        float fpsWidth = ImGui::CalcTextSize(fpsBuf).x + 8.0f;
        ImGui::SameLine(io.DisplaySize.x - fpsWidth);
        ImGui::TextDisabled("%s", fpsBuf);

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
};
