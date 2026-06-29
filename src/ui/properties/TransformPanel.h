#pragma once
#include <imgui.h>
#include <cmath>
#include "scene/SceneNode.h"

class TransformPanel {
public:
    void drawMesh(SceneNode& obj) {
        // ── Transform Collapsible Panel ───────────────────────────────────────
        ImGui::PushStyleColor(ImGuiCol_Header,
            ImVec4(0.851f, 0.467f, 0.341f, 0.15f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.25f));

        bool open = ImGui::CollapsingHeader("Transform",
            ImGuiTreeNodeFlags_DefaultOpen);
        ImGui::PopStyleColor(2);

        if (!open) return;

        ImGui::PushStyleColor(ImGuiCol_ChildBg,
            ImVec4(0.13f, 0.13f, 0.12f, 0.6f));
        ImGui::BeginChild("##transform_body",
            ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);

        ImGui::Spacing();

        // ─── Position ─────────────────────────────────────────────────────────
        sectionLabel("Position");
        drawAxisRow("pos_x", "X", obj.position.x, 0.01f, 0.0f);
        drawAxisRow("pos_y", "Y", obj.position.y, 0.01f, 0.0f);
        drawAxisRow("pos_z", "Z", obj.position.z, 0.01f, 0.0f);

        ImGui::Spacing();

        // ─── Rotation ─────────────────────────────────────────────────────────
        sectionLabel("Rotation");
        glm::vec3 euler   = obj.getEuler();
        bool      changed = false;
        changed |= drawAxisRow("rot_x", "X", euler.x, 0.5f, 0.0f);
        changed |= drawAxisRow("rot_y", "Y", euler.y, 0.5f, 0.0f);
        changed |= drawAxisRow("rot_z", "Z", euler.z, 0.5f, 0.0f);
        if (changed) obj.setEuler(euler);

        ImGui::Spacing();

        // ─── Scale ────────────────────────────────────────────────────────────
        sectionLabel("Scale");
        drawAxisRow("scl_x", "X", obj.scale.x, 0.01f, 1.0f, 0.001f, 100.0f);
        drawAxisRow("scl_y", "Y", obj.scale.y, 0.01f, 1.0f, 0.001f, 100.0f);
        drawAxisRow("scl_z", "Z", obj.scale.z, 0.01f, 1.0f, 0.001f, 100.0f);

        ImGui::Spacing();
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    void drawLight(SceneNode& obj) {
        ImGui::PushStyleColor(ImGuiCol_Header,
            ImVec4(0.851f, 0.467f, 0.341f, 0.15f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.25f));

        bool open = ImGui::CollapsingHeader("Transform",
            ImGuiTreeNodeFlags_DefaultOpen);
        ImGui::PopStyleColor(2);

        if (!open) return;

        ImGui::PushStyleColor(ImGuiCol_ChildBg,
            ImVec4(0.13f, 0.13f, 0.12f, 0.6f));
        ImGui::BeginChild("##transform_light",
            ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);

        ImGui::Spacing();
        sectionLabel("Position");
        drawAxisRow("lpos_x", "X", obj.position.x, 0.05f, 0.0f);
        drawAxisRow("lpos_y", "Y", obj.position.y, 0.05f, 0.0f);
        drawAxisRow("lpos_z", "Z", obj.position.z, 0.05f, 0.0f);

        ImGui::Spacing();
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    void drawCamera(SceneNode& obj) {
        ImGui::PushStyleColor(ImGuiCol_Header,
            ImVec4(0.851f, 0.467f, 0.341f, 0.15f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.25f));

        bool open = ImGui::CollapsingHeader("Transform",
            ImGuiTreeNodeFlags_DefaultOpen);
        ImGui::PopStyleColor(2);

        if (!open) return;

        ImGui::PushStyleColor(ImGuiCol_ChildBg,
            ImVec4(0.13f, 0.13f, 0.12f, 0.6f));
        ImGui::BeginChild("##transform_cam",
            ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);

        ImGui::Spacing();
        sectionLabel("Position");
        drawAxisRow("cpos_x", "X", obj.position.x, 0.05f, 0.0f);
        drawAxisRow("cpos_y", "Y", obj.position.y, 0.05f, 0.0f);
        drawAxisRow("cpos_z", "Z", obj.position.z, 0.05f, 0.0f);

        ImGui::Spacing();
        sectionLabel("Rotation");

        glm::vec3 euler = glm::degrees(glm::eulerAngles(obj.rotation));
        bool changed = false;
        changed |= drawAxisRow("crot_x", "X", euler.x, 1.0f, 0.0f);
        changed |= drawAxisRow("crot_y", "Y", euler.y, 1.0f, 0.0f);
        changed |= drawAxisRow("crot_z", "Z", euler.z, 1.0f, 0.0f);
        if (changed)
            obj.rotation = glm::quat(glm::radians(euler));

        ImGui::Spacing();
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

private:
    // ── section label ─────────────────────────────────────────────────────────
    void sectionLabel(const char* label) {
        ImGui::PushStyleColor(ImGuiCol_Text,
            ImVec4(0.600f, 0.590f, 0.570f, 1.0f));
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f);
        ImGui::TextUnformatted(label);
        ImGui::PopStyleColor();
    }

    bool drawAxisRow(const char*  id,
                     const char*  axis,
                     float&       value,
                     float        speed,
                     float        resetVal,
                     float        vMin = -FLT_MAX,
                     float        vMax =  FLT_MAX)
    {
        if (std::abs(value) < 1e-6f) value = 0.0f;

        ImGui::PushID(id);

        ImVec4 axisColor;
        if      (axis[0] == 'X') axisColor = ImVec4(0.86f, 0.27f, 0.27f, 1.0f);
        else if (axis[0] == 'Y') axisColor = ImVec4(0.39f, 0.72f, 0.29f, 1.0f);
        else                     axisColor = ImVec4(0.35f, 0.55f, 0.95f, 1.0f);

        ImVec2 lblMin = ImGui::GetCursorScreenPos();
        ImGui::PushStyleColor(ImGuiCol_Button,
            ImVec4(axisColor.x*0.35f, axisColor.y*0.35f, axisColor.z*0.35f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
            ImVec4(axisColor.x*0.35f, axisColor.y*0.35f, axisColor.z*0.35f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, axisColor);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
        ImGui::Button(axis, ImVec2(20.0f, 0));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);

        ImGui::SameLine(0.0f, 3.0f);

        // ── drag float ────────────────────────────────────────────────────────
        float  resetBtnW = 22.0f;
        float  spacing   = 3.0f;
        ImGui::SetNextItemWidth(
            ImGui::GetContentRegionAvail().x - resetBtnW - spacing);
        bool changed = UIHelpers::DragFloat("##v", &value, speed,
                                        vMin, vMax, "%.3f");
        UIHelpers::dragEditTooltip();

        ImGui::SameLine(0.0f, spacing);

        // ── reset button ──────────────────────────────────────────────────────
        ImGui::PushStyleColor(ImGuiCol_Button,
            ImVec4(0.18f, 0.18f, 0.17f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.60f));
        ImGui::PushStyleColor(ImGuiCol_Text,
            ImVec4(0.55f, 0.54f, 0.52f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
        if (ImGui::Button("↺", ImVec2(resetBtnW, 0))) {
            value   = resetVal;
            changed = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Reset to %.3f", resetVal);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);

        ImGui::PopID();
        return changed;
    }
};
