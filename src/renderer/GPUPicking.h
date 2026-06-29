#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>
#include <iostream>
#include "Shader.h"
#include "../scene/SceneNode.h"

// ─── GPUPicking ───────────────────────────────────────────────────────────────
// Renders each object with a unique solid color encoding its index+1 into an
// RGBA8 FBO, then reads back the single pixel under the cursor.
//
// Encoding: index+1 packed as (R, G, B) — supports up to 16M objects.
// Index 0 is reserved for "no object" (clear color = black).
//
// Cost: one extra render pass per pick event (mouse click), not per frame.

class GPUPicking {
public:
    bool init(int w, int h) {
        width  = w;
        height = h;
        if (!_createFBO(w, h)) return false;

        const char* vertSrc = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main() { gl_Position = projection * view * model * vec4(aPos, 1.0); }
)";
        const char* fragSrc = R"(
#version 330 core
uniform vec3 pickColor;
out vec4 FragColor;
void main() { FragColor = vec4(pickColor, 1.0); }
)";
        m_shader.init(vertSrc, fragSrc);
        return m_shader.isValid();
    }

    void resize(int w, int h) {
        if (w == width && h == height) return;
        _destroyFBO();
        _createFBO(w, h);
        width  = w;
        height = h;
    }

    // Returns the object index under (mouseX, mouseY) in viewport coords,
    // or -1 if nothing was hit.
    int pick(float mouseX, float mouseY,
             float vpX,    float vpY,
             float vpW,    float vpH,
             const glm::mat4& view,
             const glm::mat4& proj,
             const std::vector<SceneNode>& objects,
             Mesh& cubeMesh, Mesh& planeMesh)
    {
        if (!m_fbo || !m_shader.isValid()) return -1;

        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
        glViewport(0, 0, width, height);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);

        m_shader.use();
        m_shader.setMat4("view",       view);
        m_shader.setMat4("projection", proj);

        for (int i = 0; i < (int)objects.size(); i++) {
            const auto& obj = objects[i];
            if (!obj.visible || obj.locked) continue;
            if (obj.type != NodeType::Mesh &&
                obj.type != NodeType::PointLight &&
                obj.type != NodeType::Camera) continue;

            // Encode i+1 into RGB (0 = no hit)
            int enc = i + 1;
            glm::vec3 col(
                ((enc >> 0) & 0xFF) / 255.0f,
                ((enc >> 8) & 0xFF) / 255.0f,
                ((enc >>16) & 0xFF) / 255.0f);
            m_shader.setVec3("pickColor", col);

            // Use world-space transform so parented objects pick correctly
            glm::mat4 model = obj.buildWorldModel(objects);
            if (obj.type == NodeType::PointLight ||
                obj.type == NodeType::Camera) {
                // Small cube proxy — keep only the translation/rotation, scale to 0.24
                model = glm::mat4(glm::mat3(model));  // strip scale
                model[3] = glm::vec4(glm::vec3(obj.position), 1.0f);
                model = glm::scale(model, glm::vec3(0.24f));
            }
            m_shader.setMat4("model", model);

            if (obj.type == NodeType::Mesh) {
                if (obj.isImported() && !obj.subMeshes.empty())
                    for (const auto& sub : obj.subMeshes) sub.draw();
                else if (obj.isPlane()) planeMesh.draw();
                else                    cubeMesh.draw();
            } else {
                cubeMesh.draw();   // proxy for lights / cameras
            }
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // Read the pixel under the cursor (flip Y — OpenGL is bottom-left)
        float relX = mouseX - vpX;
        float relY = mouseY - vpY;
        // Map to FBO pixel coords (FBO matches viewport size)
        int px = (int)(relX * (float)width  / vpW);
        int py = (int)((vpH - relY) * (float)height / vpH);  // flip Y

        if (px < 0 || px >= width || py < 0 || py >= height) return -1;

        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
        unsigned char pixel[4] = {0, 0, 0, 0};
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(px, py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);

        int enc = pixel[0] | (pixel[1] << 8) | (pixel[2] << 16);
        if (enc == 0) return -1;
        int idx = enc - 1;
        if (idx < 0 || idx >= (int)objects.size()) return -1;
        return idx;
    }

    void cleanup() {
        _destroyFBO();
        m_shader.cleanup();
    }

    int width  = 0;
    int height = 0;

private:
    GLuint m_fbo     = 0;
    GLuint m_colorTex = 0;
    GLuint m_depthRBO = 0;
    Shader m_shader;

    bool _createFBO(int w, int h) {
        glGenFramebuffers(1, &m_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

        glGenTextures(1, &m_colorTex);
        glBindTexture(GL_TEXTURE_2D, m_colorTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, m_colorTex, 0);

        glGenRenderbuffers(1, &m_depthRBO);
        glBindRenderbuffer(GL_RENDERBUFFER, m_depthRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                  GL_RENDERBUFFER, m_depthRBO);

        bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
        if (!ok) std::cerr << "[GPUPicking] FBO not complete!\n";
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return ok;
    }

    void _destroyFBO() {
        if (m_fbo)      { glDeleteFramebuffers(1,  &m_fbo);      m_fbo      = 0; }
        if (m_colorTex) { glDeleteTextures(1,       &m_colorTex); m_colorTex = 0; }
        if (m_depthRBO) { glDeleteRenderbuffers(1,  &m_depthRBO); m_depthRBO = 0; }
    }
};
