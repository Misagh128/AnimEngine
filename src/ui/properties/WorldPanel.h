#pragma once
#include <imgui.h>
#include <nfd.h>
#include <cmath>
#include <string>
#include "renderer/WorldData.h"

class WorldPanel {
public:
    void draw(WorldData& world) {
        ImGui::Spacing();

        // ── Surface ───────────────────────────────────────────────────────────
        _header("Surface");
        if (ImGui::CollapsingHeader("Surface##hdr", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.13f, 0.13f, 0.12f, 0.6f));
            ImGui::BeginChild("##world_surf", ImVec2(0,0), ImGuiChildFlags_AutoResizeY);
            ImGui::Spacing();

            const char* modes[] = { "Color", "Environment" };
            int modeIdx = (int)world.mode;
            ImGui::Text("Surface"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##surfmode", &modeIdx, modes, 2))
                world.mode = (SurfaceMode)modeIdx;
            ImGui::Spacing();

            if (world.mode == SurfaceMode::Color) {
                ImGui::Text("Color"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                ImGui::ColorEdit3("##skycolor", &world.skyColor.r);
            } else {
                ImGui::Text("Texture"); ImGui::SameLine(90.0f);
                if (world.envTexture.loaded) {
                    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.18f,0.55f,0.18f,1));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f,0.70f,0.25f,1));
                    if (ImGui::Button("Selected##envtex")) _openEnvTexture(world);
                    ImGui::PopStyleColor(2);
                    ImGui::SameLine();
                    if (ImGui::Button("Clear##envtex")) {
                        world.envTexture.cleanup();
                        world.envTexturePath.clear();
                    }
                } else {
                    if (ImGui::Button("Open##envtex")) _openEnvTexture(world);
                }
                ImGui::Text("Strength"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##envstrength", &world.envStrength, 0.0f, 100.0f, "%.2f");
            }
            ImGui::Spacing();
            ImGui::EndChild();
            ImGui::PopStyleColor();
        }

        // ── Transform — فقط در Environment mode ──────────────────────────────
        if (world.mode == SurfaceMode::EnvironmentTexture) {
            ImGui::Spacing();
            _header("Transform");
            if (ImGui::CollapsingHeader("Transform##hdr")) {
                ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.13f,0.13f,0.12f,0.6f));
                ImGui::BeginChild("##world_xform", ImVec2(0,0), ImGuiChildFlags_AutoResizeY);
                ImGui::Spacing();

                // "Rotation" section label — همون سبک TransformPanel
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.60f,0.59f,0.57f,1.0f));
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f);
                ImGui::TextUnformatted("Rotation");
                ImGui::PopStyleColor();

                _axisRow("envrot_x", "X", world.envRotation.x, 1.0f, 0.0f);
                _axisRow("envrot_y", "Y", world.envRotation.y, 1.0f, 0.0f);
                _axisRow("envrot_z", "Z", world.envRotation.z, 1.0f, 0.0f);

                ImGui::Spacing();
                ImGui::EndChild();
                ImGui::PopStyleColor();
            }
        }
    }

private:
    // CollapsingHeader accent color — همون SettingsTab
    void _header(const char* label) {
        ImGui::PushStyleColor(ImGuiCol_Header,        ImVec4(0.851f,0.467f,0.341f,0.15f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.851f,0.467f,0.341f,0.25f));
        ImGui::PopStyleColor(2);
    }

    // دقیقاً همان drawAxisRow از TransformPanel
    bool _axisRow(const char* id, const char* axis, float& value,
                  float speed, float resetVal)
    {
        if (std::abs(value) < 1e-6f) value = 0.0f;
        ImGui::PushID(id);

        ImVec4 axisColor;
        if      (axis[0] == 'X') axisColor = ImVec4(0.86f,0.27f,0.27f,1.0f);
        else if (axis[0] == 'Y') axisColor = ImVec4(0.39f,0.72f,0.29f,1.0f);
        else                     axisColor = ImVec4(0.35f,0.55f,0.95f,1.0f);

        // axis badge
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

        // drag field
        const float resetW  = 22.0f;
        const float spacing = 3.0f;
        ImGui::SetNextItemWidth(
            ImGui::GetContentRegionAvail().x - resetW - spacing);
        bool changed = UIHelpers::DragFloat("##v", &value, speed,
                                        -360.0f, 360.0f, "%.3f");

        ImGui::SameLine(0.0f, spacing);

        // reset button — همون سبک TransformPanel
        ImGui::PushStyleColor(ImGuiCol_Button,
            ImVec4(0.18f,0.18f,0.17f,1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
            ImVec4(0.851f,0.467f,0.341f,0.60f));
        ImGui::PushStyleColor(ImGuiCol_Text,
            ImVec4(0.55f,0.54f,0.52f,1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
        if (ImGui::Button(u8"\u21BA", ImVec2(resetW, 0))) {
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

    void _openEnvTexture(WorldData& world) {
        nfdchar_t* p = nullptr;
        nfdfilteritem_t filters[] = { {"HDR / Images","hdr,exr,png,jpg,jpeg"} };
        if (NFD_OpenDialog(&p, filters, 1, nullptr) == NFD_OKAY) {
            world.envTexturePath = std::string(p);
            world.envTexture.load(world.envTexturePath);
            NFD_FreePath(p);
        }
    }
};
