#pragma once
#include <imgui.h>
#include <glm/glm.hpp>
#include "renderer/Framebuffer.h"
#include "renderer/ShadowMap.h"
#include "renderer/SSAO.h"
#include "renderer/SelectionOutline.h"
#include "renderer/GridRenderer.h"
#include "renderer/WorldData.h"
#include "renderer/Material.h"
#include "camera/Camera.h"
#include "ui/UIHelpers.h"

// ─── SettingsTab ──────────────────────────────────────────────────────────────
// Rendered as a scrollable tab inside PropertiesPanel.
// All pointers are wired up by Engine during init.

class SettingsTab {
public:
    float*                 fps            = nullptr;
    bool*                  camActive      = nullptr;
    Camera*                camera         = nullptr;
    int*                   objectCount    = nullptr;
    int*                   matCount       = nullptr;
    Framebuffer*           framebuffer    = nullptr;
    ShadowMap*             shadowMap      = nullptr;
    SSAO*                  ssao           = nullptr;
    SelectionOutline*      outline        = nullptr;
    IBLSettings*           ibl            = nullptr;
    BloomSettings*         bloom          = nullptr;
    GridRenderer*          grid           = nullptr;

    void draw() {
        ImGui::BeginChild("##settings_scroll", ImVec2(0, 0), false);

        // ── Stats ─────────────────────────────────────────────────────────────
        if (section("Stats")) {
            if (fps)         ImGui::Text("FPS        %.1f", *fps);
            if (objectCount) ImGui::Text("Objects    %d",   *objectCount);
            if (matCount)    ImGui::Text("Materials  %d",   *matCount);
        }

        // ── Camera ────────────────────────────────────────────────────────────
        if (camera && section("Camera")) {
            ImGui::Text("Mode   %s  (F)", (camActive && *camActive) ? "FLY" : "normal");
            ImGui::Text("FOV    %.1f",    camera->fov);
            UIHelpers::SliderFloat("Speed##cam",       &camera->speed,       0.5f, 30.0f);
            UIHelpers::SliderFloat("Sensitivity##cam", &camera->sensitivity, 0.01f, 0.3f);
        }

        // ── Render ────────────────────────────────────────────────────────────
        if (framebuffer && section("Render")) {
            UIHelpers::pushCheckboxStyle();

            bool msaa = framebuffer->msaaEnabled;
            if (ImGui::Checkbox("Anti-Aliasing (MSAA x8)", &msaa))
                framebuffer->setMSAA(msaa);


            UIHelpers::popCheckboxStyle();
        }

        // ── Shadow ────────────────────────────────────────────────────────────
        if (shadowMap && section("Shadow")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##shadow", &shadowMap->enabled);
            UIHelpers::popCheckboxStyle();
            if (shadowMap->enabled) {
                const char* resItems[]  = { "512", "1024", "2048", "4096" };
                const int   resValues[] = {  512,   1024,   2048,   4096  };
                int curRes = 3;
                for (int i = 0; i < 4; i++)
                    if (resValues[i] == shadowMap->resolution) { curRes = i; break; }
                if (ImGui::Combo("Resolution##shadow", &curRes, resItems, 4))
                    shadowMap->resize(resValues[curRes]);
                UIHelpers::SliderInt("PCF Radius##shadow", &shadowMap->pcfRadius, 0, 4);
                UIHelpers::SliderFloat("Bias##shadow",       &shadowMap->bias,      0.0001f, 0.05f, "%.4f");
                ImGui::Text("Shadow frustum: auto-fitted to scene bounds");
            }
        }

        // ── SSAO ──────────────────────────────────────────────────────────────
        if (ssao && section("Ambient Occlusion (SSAO)")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##ssao", &ssao->enabled);
            UIHelpers::popCheckboxStyle();
            if (ssao->enabled) {
                const char* kernelItems[]  = { "8", "16", "32", "64" };
                const int   kernelValues[] = {  8,   16,   32,   64  };
                int curKernel = 2;
                for (int i = 0; i < 4; i++)
                    if (kernelValues[i] == ssao->kernelSize) { curKernel = i; break; }
                if (ImGui::Combo("Kernel Size##ssao", &curKernel, kernelItems, 4)) {
                    ssao->kernelSize = kernelValues[curKernel];
                    ssao->kernelDirty = true;  // trigger rebuild before next SSAO pass
                }
                UIHelpers::SliderFloat("Radius##ssao", &ssao->radius, 0.05f, 2.0f);
                UIHelpers::SliderFloat("Bias##ssao",   &ssao->bias,   0.001f, 0.1f, "%.3f");
                UIHelpers::SliderFloat("Power##ssao",  &ssao->power,  0.5f,  4.0f);
                UIHelpers::pushCheckboxStyle();
                ImGui::Checkbox("Blur##ssao", &ssao->blur);
                UIHelpers::popCheckboxStyle();
            }
        }

        // ── Grid ─────────────────────────────────────────────────────────────
        if (grid && section("Grid")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Visible##grid", &grid->visible);
            UIHelpers::popCheckboxStyle();
            if (grid->visible) {
                ImGui::ColorEdit3("Color##grid", &grid->color.r);
                ImGui::Spacing();
                ImGui::Text("Cell Size"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##gridCell", &grid->cellSize, 0.1f, 10.0f, "%.2f");
                ImGui::Text("Subdivs");   ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderInt("##gridSub",  &grid->subdivisions, 1, 10);
                ImGui::Spacing();
                ImGui::Text("Near");  ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##gridNear", &grid->nearPlane, 0.01f, 10.0f, "%.2f");
                ImGui::Text("Far");   ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##gridFar",  &grid->farPlane, 10.0f, 2000.0f, "%.0f");
                ImGui::Spacing();
                UIHelpers::pushCheckboxStyle();
                ImGui::Checkbox("Show Axes##grid", &grid->showAxes);
                UIHelpers::popCheckboxStyle();
            }
        }

        // ── Selection Outline ─────────────────────────────────────────────────
        if (outline && section("Selection Outline")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##ol", &outline->enabled);
            UIHelpers::popCheckboxStyle();
            if (outline->enabled) {
                ImGui::ColorEdit3 ("Color##ol", &outline->color.r);
                UIHelpers::SliderFloat("Width##ol", &outline->width, 1.0f, 10.0f, "%.1f px");
            }
        }

        // ── IBL ───────────────────────────────────────────────────────────────
        if (ibl && section("Image Based Lighting (IBL)")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##ibl", &ibl->enabled);
            UIHelpers::popCheckboxStyle();
            if (ibl->enabled) {
                ImGui::Text("Intensity"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##iblIntensity", &ibl->intensity, 0.0f,  5.0f, "%.3f");
                ImGui::Text("Exposure");  ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##iblExposure",  &ibl->exposure,  0.1f, 10.0f, "%.2f");
                ImGui::Spacing();
                ImGui::TextDisabled("Requires Environment Texture (World tab)");
            }
        }

        // ── Bloom ─────────────────────────────────────────────────────────────
        if (bloom && section("Bloom")) {
            UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##bloom", &bloom->enabled);
            UIHelpers::popCheckboxStyle();
            if (bloom->enabled) {
                ImGui::Text("Threshold"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##bloomThresh",    &bloom->threshold, 0.0f,  2.0f, "%.3f");
                ImGui::Text("Intensity"); ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##bloomIntensity", &bloom->intensity, 0.0f,  3.0f, "%.3f");
                ImGui::Text("Radius");    ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderFloat("##bloomRadius",    &bloom->radius,    0.5f, 16.0f, "%.1f");
                ImGui::Text("Passes");    ImGui::SameLine(90.0f); ImGui::SetNextItemWidth(-1.0f);
                UIHelpers::SliderInt("##bloomPasses",     &bloom->passes,    1, 10);
            }
        }

        ImGui::EndChild();
    }

private:
    bool section(const char* label) {
        ImGui::PushStyleColor(ImGuiCol_Header,        ImVec4(0.851f, 0.467f, 0.341f, 0.15f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.851f, 0.467f, 0.341f, 0.25f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive,  ImVec4(0.851f, 0.467f, 0.341f, 0.35f));
        bool open = ImGui::CollapsingHeader(label);
        ImGui::PopStyleColor(3);
        if (open) ImGui::Spacing();
        return open;
    }
};
