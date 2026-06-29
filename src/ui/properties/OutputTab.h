#pragma once
#include <imgui.h>
#include <nfd.h>
#include <string>
#include "renderer/RenderOutput.h"

class OutputTab {
public:
    void draw(RenderOutput& out) {
        ImGui::Spacing();

        // ── Format ────────────────────────────────────────────────────────────
        if (ImGui::CollapsingHeader("Format", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Spacing();

            ImGui::Text("Resolution X"); ImGui::SameLine(110.0f); ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputInt("##resx", &out.resX, 0);
            out.resX = std::max(1, out.resX);

            ImGui::Text("Resolution Y"); ImGui::SameLine(110.0f); ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputInt("##resy", &out.resY, 0);
            out.resY = std::max(1, out.resY);

            ImGui::Text("Frame Rate");   ImGui::SameLine(110.0f); ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputInt("##fps", &out.frameRate, 0);
            out.frameRate = std::max(1, out.frameRate);

            ImGui::Spacing();

            // Quick presets
            ImGui::TextDisabled("Presets:");
            ImGui::SameLine();
            if (ImGui::SmallButton("1080p")) { out.resX = 1920; out.resY = 1080; }
            ImGui::SameLine();
            if (ImGui::SmallButton("720p"))  { out.resX = 1280; out.resY = 720;  }
            ImGui::SameLine();
            if (ImGui::SmallButton("4K"))    { out.resX = 3840; out.resY = 2160; }
        }

        ImGui::Spacing();

        // ── Output ────────────────────────────────────────────────────────────
        if (ImGui::CollapsingHeader("Output", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Spacing();

            // Output path
            char pathBuf[512] = {};
            strncpy(pathBuf, out.outputPath.c_str(), sizeof(pathBuf)-1);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 55.0f);
            if (ImGui::InputText("##outpath", pathBuf, sizeof(pathBuf)))
                out.outputPath = pathBuf;
            ImGui::SameLine();
            if (ImGui::Button("Open##outdir")) {
                nfdchar_t* p = nullptr;
                if (NFD_PickFolder(&p, nullptr) == NFD_OKAY && p) {
                    out.outputPath = std::string(p);
                    NFD_FreePath(p);
                }
            }

            ImGui::Spacing();

            // File format
            const char* fmtItems[] = { "PNG (.png)" };
            int fmtIdx = 0; // only PNG for now
            ImGui::Text("File Format"); ImGui::SameLine(110.0f); ImGui::SetNextItemWidth(-1.0f);
            ImGui::Combo("##outfmt", &fmtIdx, fmtItems, 1);
            out.format = OutputFormat::PNG;
        }
    }
};
