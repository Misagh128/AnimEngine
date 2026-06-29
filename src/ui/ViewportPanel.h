#pragma once
#include <GL/glew.h>
#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <string>
#include <vector>
#include "ui/Gizmo.h"
#include "scene/SceneNode.h"
#include "ecs/Components.h"
#include "renderer/Framebuffer.h"
#include "plugin-core/EngineContext.h"
#include "plugin-core/PluginManager.h"
#include "../../external/icons/IconsFontAwesome6.h"

class ViewportPanel {
public:
    Gizmo*         gizmo   = nullptr;
    Framebuffer*   fb      = nullptr;
    PluginManager* plugins = nullptr;
    EngineContext* ctx     = nullptr;

    ViewportInfo vpInfo;
    int activeCamIndex = -1;

    void draw(std::vector<SceneNode>& objects,
              int                     selectedIndex,
              bool                    camActive,
              const glm::mat4&        view,
              const glm::mat4&        proj)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("Viewport");

        _drawToolbar(objects);

        ImVec2 vpPos  = ImGui::GetCursorScreenPos();
        ImVec2 vpSize = ImGui::GetContentRegionAvail();

        vpInfo.x = vpPos.x;  vpInfo.y = vpPos.y;
        vpInfo.w = vpSize.x; vpInfo.h = vpSize.y;
        if (ctx) *ctx->viewport = vpInfo;

        if ((int)vpSize.x > 0 && (int)vpSize.y > 0 && fb) {
            ImGui::Image((ImTextureID)(intptr_t)fb->texture,
                         vpSize, ImVec2(0,1), ImVec2(1,0));

            if (plugins && ctx) plugins->renderUIAll(*ctx);

            if (!camActive && gizmo && selectedIndex >= 0 &&
                selectedIndex < (int)objects.size())
                _drawGizmo(objects[selectedIndex], objects, view, proj);
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

private:
    // ─── Toolbar ─────────────────────────────────────────────────────────────
    // Rendered as a plain ImGui window (not a child window) docked at the top
    // of the Viewport tab. Using a regular window instead of BeginChild means
    // tooltips inherit the global font stack correctly and render at normal size.

    void _drawToolbar(std::vector<SceneNode>& objects) {
        // Style overrides scoped to toolbar only
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,   ImVec2(4, 0));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.098f, 0.098f, 0.094f, 0.97f));

        const float toolbarH = ImGui::GetFrameHeightWithSpacing() + 4.0f;
        ImGui::BeginChild("##vp_toolbar", ImVec2(0, toolbarH), false,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        // Vertically center all widgets
        const float cy = (toolbarH - ImGui::GetFrameHeight()) * 0.5f;

        // ── Camera selector ───────────────────────────────────────────────────
        ImGui::SetCursorPosY(cy);
        _drawCameraCombo(objects);

        _divider();

        // ── Gizmo mode buttons ────────────────────────────────────────────────
        if (gizmo) {
            ImGui::SetCursorPosY(cy);
            _gizmoBtn("G", ImGuizmo::TRANSLATE, "Translate (G)");
            ImGui::SameLine(0, 3);
            ImGui::SetCursorPosY(cy);
            _gizmoBtn("R", ImGuizmo::ROTATE,    "Rotate (R)");
            ImGui::SameLine(0, 3);
            ImGui::SetCursorPosY(cy);
            _gizmoBtn("S", ImGuizmo::SCALE,     "Scale (S)");
        }

        // ── Shading mode buttons (right-aligned) ──────────────────────────────
        {
            const float btnW   = 28.0f;
            const float gap    = 2.0f;
            const float totalW = btnW * 3 + gap * 2 + 8.0f;
            ImGui::SameLine(ImGui::GetWindowWidth() - totalW);
            ImGui::SetCursorPosY(cy);

            ViewportShadingMode* mode = ctx ? &ctx->shadingMode : nullptr;
            auto cur = mode ? *mode : ViewportShadingMode::Rendered;

            _shadingBtn(ICON_FA_BORDER_ALL,         ViewportShadingMode::Wireframe,
                        "Viewport Shading: Wireframe",        cur, mode, btnW);
            ImGui::SameLine(0, gap);
            ImGui::SetCursorPosY(cy);
            _shadingBtn(ICON_FA_CIRCLE_HALF_STROKE, ViewportShadingMode::MaterialPreview,
                        "Viewport Shading: Material Preview", cur, mode, btnW);
            ImGui::SameLine(0, gap);
            ImGui::SetCursorPosY(cy);
            _shadingBtn(ICON_FA_CIRCLE_DOT,         ViewportShadingMode::Rendered,
                        "Viewport Shading: Rendered",         cur, mode, btnW);
        }

        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }

    // ── Camera combo ──────────────────────────────────────────────────────────
    void _drawCameraCombo(std::vector<SceneNode>& objects) {
        // Collect camera nodes
        std::vector<int> camIndices;
        for (int i = 0; i < (int)objects.size(); i++)
            if (objects[i].type == NodeType::Camera)
                camIndices.push_back(i);

        // Validate active cam index
        if (activeCamIndex != -1) {
            bool found = false;
            for (int idx : camIndices) if (idx == activeCamIndex) { found = true; break; }
            if (!found) activeCamIndex = -1;
        }

        const std::string curLabel = (activeCamIndex == -1)
            ? "View Camera" : objects[activeCamIndex].name;

        // Measure width to fit longest camera name
        float comboW = 150.0f;
        for (int idx : camIndices) {
            float w = ImGui::CalcTextSize(objects[idx].name.c_str()).x + 40.0f;
            comboW = std::max(comboW, w);
        }

        ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.16f, 0.16f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.22f, 0.22f, 0.21f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Button,         ImVec4(0.16f, 0.16f, 0.15f, 1.0f));
        ImGui::SetNextItemWidth(comboW);

        if (ImGui::BeginCombo("##vpcam", curLabel.c_str())) {
            // "View Camera" option
            bool viewSel = (activeCamIndex == -1);
            if (ImGui::Selectable("View Camera", viewSel)) activeCamIndex = -1;
            if (viewSel) ImGui::SetItemDefaultFocus();

            if (!camIndices.empty()) ImGui::Separator();

            for (int idx : camIndices) {
                bool isSel = (activeCamIndex == idx);
                ImGui::PushID(idx);
                if (ImGui::Selectable(objects[idx].name.c_str(), isSel))
                    activeCamIndex = idx;
                if (isSel) ImGui::SetItemDefaultFocus();
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        ImGui::PopStyleColor(3);
    }

    // ── Divider ───────────────────────────────────────────────────────────────
    void _divider() {
        ImGui::SameLine(0, 10);
        const ImVec2 p  = ImGui::GetCursorScreenPos();
        const float  h  = ImGui::GetFrameHeight();
        const float  y0 = ImGui::GetWindowPos().y + (ImGui::GetWindowHeight() - h) * 0.5f;
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(p.x, y0 + 3),
            ImVec2(p.x, y0 + h - 3),
            IM_COL32(70, 70, 68, 220), 1.0f);
        ImGui::Dummy(ImVec2(1.0f, h));
        ImGui::SameLine(0, 10);
    }

    // ── Gizmo mode button ─────────────────────────────────────────────────────
    void _gizmoBtn(const char* label, ImGuizmo::OPERATION op, const char* tooltip) {
        const bool active = gizmo && (gizmo->operation == op);
        ImGui::PushStyleColor(ImGuiCol_Button,
            active ? ImVec4(0.851f, 0.467f, 0.341f, 0.80f)
                   : ImVec4(0.18f,  0.18f,  0.17f,  1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,
            ImVec4(0.780f, 0.400f, 0.280f, 1.0f));

        if (ImGui::Button(label) && gizmo)
            gizmo->operation = op;

        ImGui::PopStyleColor(3);

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("%s", tooltip);
    }

    // ── Shading mode button ───────────────────────────────────────────────────
    void _shadingBtn(const char* icon,
                     ViewportShadingMode btnMode, const char* tooltip,
                     ViewportShadingMode cur, ViewportShadingMode* out,
                     float w)
    {
        const bool active = (cur == btnMode);
        ImGui::PushStyleColor(ImGuiCol_Button,
            active ? ImVec4(0.851f, 0.467f, 0.341f, 0.85f)
                   : ImVec4(0.18f,  0.18f,  0.17f,  1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
            ImVec4(0.851f, 0.467f, 0.341f, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,
            ImVec4(0.780f, 0.400f, 0.280f, 1.0f));

        if (ImGui::Button(icon, ImVec2(w, 0)) && out)
            *out = btnMode;

        ImGui::PopStyleColor(3);

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
            ImGui::SetTooltip("%s", tooltip);
    }

    // ── Transform gizmo ───────────────────────────────────────────────────────
    void _drawGizmo(SceneNode&                    obj,
                    const std::vector<SceneNode>& allObjects,
                    const glm::mat4&              view,
                    const glm::mat4&              proj)
    {
        gizmo->beginFrame(ImVec2(vpInfo.x, vpInfo.y), ImVec2(vpInfo.w, vpInfo.h));

        const ImGuizmo::OPERATION op = (obj.type == NodeType::PointLight)
            ? ImGuizmo::TRANSLATE : gizmo->operation;

        glm::mat4 worldModel = obj.buildWorldModel(allObjects);

        if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj),
                                 op, ImGuizmo::LOCAL, glm::value_ptr(worldModel)))
        {
            glm::mat4 localModel = worldModel;
            if (obj.parentId >= 0) {
                for (const auto& n : allObjects) {
                    if (n.id == obj.parentId) {
                        localModel = glm::inverse(n.buildWorldModel(allObjects)) * worldModel;
                        break;
                    }
                }
            }

            if (obj.type == NodeType::PointLight) {
                obj.position = glm::vec3(localModel[3]);
            } else {
                glm::vec3 skew; glm::vec4 persp;
                glm::decompose(localModel, obj.scale, obj.rotation,
                               obj.position, skew, persp);
                obj.rotation     = glm::normalize(obj.rotation);
                obj.m_eulerDirty = true;
            }
        }
    }
};
