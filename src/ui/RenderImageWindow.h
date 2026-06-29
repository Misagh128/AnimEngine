#pragma once
#include <GL/glew.h>
#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <vector>
#include <cstring>
#include <filesystem>
#include <functional>
#include "renderer/RenderOutput.h"
#include "stb_image_write.h"
#include "scene/SceneNode.h"
#include "ecs/Components.h"

class RenderImageWindow {
public:
    bool open = false;

    using RenderFn = std::function<bool(int w, int h,
                                        const glm::mat4& view,
                                        const glm::mat4& proj,
                                        std::vector<unsigned char>& outPixels)>;

    void draw(const RenderOutput&           out,
              const std::vector<SceneNode>& objects,
              RenderFn                      renderFn)
    {
        if (!open) return;

        if (!m_started) {
            m_started   = true;
            m_done      = false;
            m_error     = "";
            m_progress  = 0.0f;
            m_savedPath = "";
            _doRender(out, objects, renderFn);
        }

        // ── Modal ─────────────────────────────────────────────────────────────
        ImGui::SetNextWindowSize(ImVec2(440, 170), ImGuiCond_Always);
        ImGui::SetNextWindowPos(
            ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f,
                   ImGui::GetIO().DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));

        ImGui::Begin("Render Image", &open,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove);

        if (!m_done && m_error.empty()) {
            ImGui::Text("Rendering %dx%d ...", out.resX, out.resY);
            ImGui::Spacing();
            ImGui::ProgressBar(m_progress, ImVec2(-1, 0));
        } else if (!m_error.empty()) {
            ImGui::TextColored(ImVec4(1, 0.3f, 0.3f, 1), "Error:");
            ImGui::TextWrapped("%s", m_error.c_str());
        } else {
            ImGui::TextColored(ImVec4(0.4f, 1, 0.4f, 1), "Done!");
            ImGui::Spacing();
            ImGui::TextWrapped("Saved: %s", m_savedPath.c_str());
        }

        ImGui::Spacing();
        if (m_done || !m_error.empty()) {
            if (ImGui::Button("Close", ImVec2(-1, 0))) {
                open      = false;
                m_started = false;
            }
        }
        ImGui::End();
    }

    void reset() { m_started = false; m_done = false; m_error = ""; }

private:
    bool        m_started   = false;
    bool        m_done      = false;
    float       m_progress  = 0.0f;
    std::string m_error;
    std::string m_savedPath;

    void _doRender(const RenderOutput&           out,
                   const std::vector<SceneNode>& objects,
                   RenderFn                      renderFn)
    {
        m_progress = 0.1f;

        // ── Find first Camera node ─────────────────────────────────────────────
        glm::mat4 view(1), proj(1);
        bool foundCam = false;
        for (const auto& obj : objects) {
            if (obj.type != NodeType::Camera) continue;
            const CameraComponent* cc = obj.camera();
            float fov   = cc ? cc->fov      : 60.0f;
            float nearC = cc ? cc->nearClip : 0.1f;
            float farC  = cc ? cc->farClip  : 1000.0f;
            float asp   = (float)out.resX / (float)out.resY;
            glm::vec3 front = glm::normalize(obj.rotation * glm::vec3(0, 0, -1));
            view     = glm::lookAt(obj.position, obj.position + front, glm::vec3(0, 1, 0));
            proj     = glm::perspective(glm::radians(fov), asp, nearC, farC);
            foundCam = true;
            break;
        }
        if (!foundCam) {
            m_error = "No Camera object in scene. Add a Camera node first.";
            m_done  = true; return;
        }

        m_progress = 0.2f;

        // ── Validate output dir ────────────────────────────────────────────────
        std::string dir = out.outputPath.empty() ? "." : out.outputPath;
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) {
            m_error = "Cannot create output dir: " + dir;
            m_done  = true; return;
        }

        m_progress = 0.35f;

        // ── Call pipeline offscreen render ────────────────────────────────────
        std::vector<unsigned char> pixels;
        if (!renderFn(out.resX, out.resY, view, proj, pixels)) {
            m_error = "Render pipeline failed.";
            m_done  = true; return;
        }

        m_progress = 0.8f;

        // ── Flip vertically (OpenGL origin = bottom-left) ─────────────────────
        int rowBytes = out.resX * 3;
        std::vector<unsigned char> flipped(pixels.size());
        for (int y = 0; y < out.resY; y++)
            memcpy(flipped.data() + y * rowBytes,
                   pixels.data() + (out.resY - 1 - y) * rowBytes,
                   rowBytes);

        m_progress = 0.9f;

        // ── Save PNG ──────────────────────────────────────────────────────────
        std::string outPath = (std::filesystem::path(dir) / "render.png").string();
        if (!stbi_write_png(outPath.c_str(), out.resX, out.resY, 3,
                            flipped.data(), rowBytes)) {
            m_error = "stbi_write_png failed: " + outPath;
            m_done  = true; return;
        }

        m_savedPath = outPath;
        m_progress  = 1.0f;
        m_done      = true;
        std::cout << "[Render] Saved: " << outPath << "\n";
    }
};
