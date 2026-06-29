#pragma once
#include <imgui.h>
#include <nfd.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstring>
#include "renderer/Material.h"
#include "renderer/MaterialLibrary.h"
#include "renderer/Texture.h"
#include "scene/SceneNode.h"

struct PendingTextureLoad {
    Texture*    target;
    std::string path;
};

class MaterialPanel {
public:
    std::vector<PendingTextureLoad>* pendingLoads = nullptr;
    MaterialLibrary*                 library      = nullptr;

    void draw(SceneNode& node) {
        if (!library) return;
        ImGui::Spacing();
        _drawSlotList(node);
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        Material* mat = node.activeMaterial();
        if (mat) {
            // ── Collapsing header wrapping all material content ────────────────
            std::string header = "Material: " + mat->name;
            if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                _drawMaterialSettings(*mat);
        } else {
            ImGui::TextDisabled("No material slot");
        }
    }

private:
    char m_renameBuf[64] = {};
    int  m_renamingSlot  = -1;
    char m_searchBuf[64] = {};

    // ── Slot list ─────────────────────────────────────────────────────────────
    void _drawSlotList(SceneNode& node) {
        // Add / Remove buttons
        if (ImGui::Button("+ Add"))
            ImGui::OpenPopup("mat_add_popup");
        ImGui::SameLine();
        bool hasSlots = !node.materialSlots.empty();
        if (!hasSlots) ImGui::BeginDisabled();
        if (ImGui::Button("- Remove") && hasSlots)
            _removeActiveSlot(node);
        if (!hasSlots) ImGui::EndDisabled();

        _drawAddPopup(node);

        // ListBox filtered by search
        ImGui::Spacing();
        std::string filter(m_searchBuf);
        std::transform(filter.begin(), filter.end(), filter.begin(), ::tolower);

        float listH = ImGui::GetTextLineHeightWithSpacing() * 5.5f;
        if (ImGui::BeginListBox("##mat_slots", ImVec2(-1, listH))) {
            for (int i = 0; i < (int)node.materialSlots.size(); i++) {
                auto& slot = node.materialSlots[i];

                // Filter by search
                if (!filter.empty()) {
                    std::string nameLower = slot->name;
                    std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
                    if (nameLower.find(filter) == std::string::npos) continue;
                }

                ImGui::PushID(i);
                bool selected = (node.activeMaterialIndex == i);

                // Inline rename: show InputText instead of label when renaming this slot
                if (m_renamingSlot == i) {
                    ImGui::SetNextItemWidth(-1.0f);
                    ImGui::SetKeyboardFocusHere();
                    if (ImGui::InputText("##rename_inline", m_renameBuf, sizeof(m_renameBuf),
                        ImGuiInputTextFlags_EnterReturnsTrue |
                        ImGuiInputTextFlags_AutoSelectAll))
                    {
                        if (strlen(m_renameBuf) > 0)
                            slot->name = m_renameBuf;
                        m_renamingSlot = -1;
                    }
                    // Cancel on Escape or focus lost
                    if (ImGui::IsItemDeactivated() && m_renamingSlot == i) {
                        if (strlen(m_renameBuf) > 0)
                            slot->name = m_renameBuf;
                        m_renamingSlot = -1;
                    }
                } else {
                    std::string label = "  " + slot->name;
                    if (ImGui::Selectable(label.c_str(), selected))
                        node.activeMaterialIndex = i;

                    // Double-click → start inline rename
                    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
                        m_renamingSlot = i;
                        std::strncpy(m_renameBuf, slot->name.c_str(), sizeof(m_renameBuf)-1);
                        m_renameBuf[sizeof(m_renameBuf)-1] = '\0';
                    }
                }

                ImGui::PopID();
            }
            ImGui::EndListBox();
        }

        if (!node.materialSlots.empty())
            node.activeMaterialIndex = std::clamp(
                node.activeMaterialIndex, 0, (int)node.materialSlots.size()-1);

        // Search bar below the list
        ImGui::Spacing();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##matsearch", "Search materials...",
            m_searchBuf, sizeof(m_searchBuf));
    }

    void _drawAddPopup(SceneNode& node) {
        if (!ImGui::BeginPopup("mat_add_popup")) return;

        ImGui::SeparatorText("Create New");
        if (ImGui::MenuItem("New Material")) {
            node.materialSlots.push_back(library->create());
            node.activeMaterialIndex = (int)node.materialSlots.size()-1;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SeparatorText("Use Existing");
        for (auto& libMat : library->materials) {
            bool linked = false;
            for (auto& s : node.materialSlots) if (s == libMat) { linked = true; break; }
            int  users  = (int)libMat.use_count() - 1;
            std::string label = libMat->name + "  (" + std::to_string(users)
                              + " user" + (users != 1 ? "s" : "") + ")";
            if (linked) ImGui::BeginDisabled();
            if (ImGui::MenuItem(label.c_str())) {
                node.materialSlots.push_back(libMat);
                node.activeMaterialIndex = (int)node.materialSlots.size()-1;
                ImGui::CloseCurrentPopup();
            }
            if (linked) ImGui::EndDisabled();
        }
        ImGui::EndPopup();
    }

    void _removeActiveSlot(SceneNode& node) {
        if (node.materialSlots.empty()) return;
        int idx = std::clamp(node.activeMaterialIndex, 0, (int)node.materialSlots.size()-1);
        node.materialSlots.erase(node.materialSlots.begin() + idx);
        int maxIdx = std::max(0, (int)node.materialSlots.size()-1);
        node.activeMaterialIndex = std::clamp(node.activeMaterialIndex, 0, maxIdx);
    }

    // ── Material settings (inside collapsing header) ──────────────────────────
    void _drawMaterialSettings(Material& mat) {
        ImGui::Spacing();
        const char* modes[] = { "Color", "Image Texture", "Emission" };
        int modeIdx = (int)mat.mode;
        ImGui::Text("Base Color"); ImGui::SameLine(90.0f);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##basecolor", &modeIdx, modes, 3))
            mat.mode = (BaseColorMode)modeIdx;

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if      (mat.mode == BaseColorMode::Color)        _drawColorMode(mat);
        else if (mat.mode == BaseColorMode::ImageTexture) _drawTextureMode(mat);
        else                                              _drawEmissionMode(mat);
    }

    void _drawColorMode(Material& mat) {
        ImGui::Text("Color");     ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        ImGui::ColorEdit3("##color",      &mat.color.r);
        ImGui::Text("Metallic");  ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        UIHelpers::SliderFloat("##metallic",  &mat.metallic,  0.0f, 1.0f);
        ImGui::Text("Roughness"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        UIHelpers::SliderFloat("##roughness", &mat.roughness, 0.0f, 1.0f);
    }

    void _drawEmissionMode(Material& mat) {
        ImGui::Text("Color");    ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        ImGui::ColorEdit3("##emcolor",    &mat.emissionColor.r);
        ImGui::Text("Strength"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        UIHelpers::SliderFloat("##emstrength", &mat.emissionStrength, 0.0f, 100.0f, "%.3f");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextDisabled("PBR (affects specular tint)");
        ImGui::Text("Metallic");  ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        UIHelpers::SliderFloat("##em_metal",  &mat.metallic,  0.0f, 1.0f);
        ImGui::Text("Roughness"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
        UIHelpers::SliderFloat("##em_rough",  &mat.roughness, 0.0f, 1.0f);
    }

    void _drawTextureMode(Material& mat) {
        // Albedo
        ImGui::SeparatorText("Albedo");
        _drawTextureRow("##alb", mat.albedoTex, mat.textureName());

        ImGui::Spacing();

        // Normal
        ImGui::SeparatorText("Normal Map");
        _drawTextureRow("##nrm", mat.normalTex, mat.normalMapName());

        ImGui::Spacing();

        // Separate PBR maps only (Packed/ORM mode removed)
        ImGui::SeparatorText("PBR Maps");

        ImGui::Text("AO");        ImGui::SameLine(80);
        _drawTextureRow("##ao",    mat.aoTex,        mat.aoMapName());

        ImGui::Text("Roughness"); ImGui::SameLine(80);
        _drawTextureRow("##rough", mat.roughnessTex, mat.roughnessMapName());
        if (!mat.roughnessTex.loaded)
            UIHelpers::SliderFloat("##roughv",     &mat.roughness, 0.0f, 1.0f);

        ImGui::Text("Metallic");  ImGui::SameLine(80);
        _drawTextureRow("##metal", mat.metallicTex,  mat.metallicMapName());
        if (!mat.metallicTex.loaded)
            UIHelpers::SliderFloat("##metalv",    &mat.metallic, 0.0f, 1.0f);
    }

    void _drawTextureRow(const char* id, Texture& tex, const std::string& name) {
        ImGui::PushID(id);
        ImGui::TextDisabled("%s", name.c_str());
        ImGui::SameLine();
        if (ImGui::Button("Open")) _openFileDialog(tex);
        if (tex.loaded) { ImGui::SameLine(); if (ImGui::Button("Clear")) tex.cleanup(); }
        ImGui::PopID();
    }

    void _openFileDialog(Texture& tex) {
        nfdchar_t* p = nullptr;
        nfdfilteritem_t filters[] = { { "Images", "png,jpg,jpeg,bmp,tga" } };
        if (NFD_OpenDialog(&p, filters, 1, nullptr) == NFD_OKAY && pendingLoads) {
            pendingLoads->push_back({ &tex, std::string(p) });
            NFD_FreePath(p);
        }
    }
};
