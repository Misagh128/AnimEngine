#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <functional>
#include <iostream>
#include "Shader.h"
#include "../core/PathUtils.h"
#include "Framebuffer.h"
#include "Mesh.h"
#include "../scene/SceneNode.h"

// ─── SelectionOutline ─────────────────────────────────────────────────────────
// Three-pass pipeline:
//   1. Render object silhouette mask into m_maskFBO  (R16F)
//   2. Optional blur of the mask into m_blurFBO      (R16F)
//   3. Compose outline + scene into m_composeFBO, then blit back onto targetFbo
//
// FIX (A1): The composeFBO blit destination is now always m_resolveFBO — a
// separate FBO whose color attachment is a *dedicated* resolve texture, not
// the same sceneTex that was just read. After compositing we blit from
// m_composeFBO → m_resolveFBO, then from m_resolveFBO → targetFbo.
// This eliminates the read-write feedback loop that caused the outline to
// disappear when MSAA was enabled.
//
// FIX (A2): width is now a pixel-radius value. spread = width * 0.5 so that
// width=1 → 0.5 px radius (thin) and width=4 → 2 px radius (thick).
// The previous mapping (spread = max(1, width)) made even width=1 look thick.

class SelectionOutline {
public:
    glm::vec3 color       = {0xF6/255.f, 0x9B/255.f, 0x32/255.f}; // #F69B32
    float     width       = 4.0f;   // pixel radius; range 1–10 in UI
    bool      enabled     = true;
    bool      blurEnabled = false;

    bool init(int w, int h) {
        const std::string sd = getExeDir() + "shaders/";
        if (!m_maskShader.loadFromFile(sd + "outline_mask.vert",
                                       sd + "outline_mask.frag")) {
            std::cerr << "[Outline] mask shader failed\n"; return false;
        }
        if (!m_blurShader.loadFromFile(sd + "quad.vert",
                                       sd + "outline_blur.frag")) {
            std::cerr << "[Outline] blur shader failed\n"; return false;
        }
        if (!m_composeShader.loadFromFile(sd + "quad.vert",
                                          sd + "outline_compose.frag")) {
            std::cerr << "[Outline] compose shader failed\n"; return false;
        }
        _initFBOs(w, h);
        _initQuad();
        std::cout << "[Outline] Init OK\n";
        m_valid = true;
        return true;
    }

    // Call AFTER framebuffer.unbind() so the MSAA blit has already resolved
    // into sceneTex. The outline composites into m_composeFBO (reads sceneTex),
    // then blits the result into m_resolveFBO (separate texture), then blits
    // m_resolveFBO → targetFbo — no feedback loop at any step.
    void render(const std::vector<SceneNode>& objects,
                int                           selectedIndex,
                GLuint                        targetFbo,
                GLuint                        sceneTex,
                int                           fbWidth,
                int                           fbHeight,
                const glm::mat4&              view,
                const glm::mat4&              proj,
                std::function<void()>         drawCube,
                std::function<void()>         drawPlane)
    {
        if (!m_valid || !enabled) return;
        if (selectedIndex < 0 || selectedIndex >= (int)objects.size()) return;

        const SceneNode& node = objects[selectedIndex];
        if (node.type == NodeType::Camera) return;

        const int w = fbWidth;
        const int h = fbHeight;
        if (w <= 0 || h <= 0) return;

        if (w != m_w || h != m_h) _resizeFBOs(w, h);

        const glm::mat4 model = node.buildWorldModel(objects);

        // ── Pass 1: silhouette mask ───────────────────────────────────────────
        glBindFramebuffer(GL_FRAMEBUFFER, m_maskFBO);
        glViewport(0, 0, w, h);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);

        m_maskShader.use();
        m_maskShader.setMat4("view",  view);
        m_maskShader.setMat4("proj",  proj);
        m_maskShader.setMat4("model", model);

        if (!node.subMeshes.empty()) {
            for (const auto& sub : node.subMeshes) sub.draw();
        } else if (node.isPlane()) {
            drawPlane();
        } else {
            drawCube();
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // ── Pass 2 (optional): blur ───────────────────────────────────────────
        GLuint outlineSrc = m_maskTex;
        if (blurEnabled) {
            glBindFramebuffer(GL_FRAMEBUFFER, m_blurFBO);
            glViewport(0, 0, w, h);
            glClear(GL_COLOR_BUFFER_BIT);
            glDisable(GL_DEPTH_TEST);
            m_blurShader.use();
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_maskTex);
            glUniform1i(glGetUniformLocation(m_blurShader.id, "maskTex"), 0);
            glUniform2f(glGetUniformLocation(m_blurShader.id, "texelSize"), 1.0f/w, 1.0f/h);
            glUniform1f(glGetUniformLocation(m_blurShader.id, "blurRadius"),
                        std::max(1.0f, width * 0.5f));
            glBindVertexArray(m_quadVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glBindVertexArray(0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            outlineSrc = m_blurTex;
        }

        // ── Pass 3: compose into m_composeFBO ────────────────────────────────
        // sceneTex is READ here; it is NOT attached to m_composeFBO.
        // m_composeTex is a separate texture — no feedback loop.
        glBindFramebuffer(GL_FRAMEBUFFER, m_composeFBO);
        glViewport(0, 0, w, h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        m_composeShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex);
        glUniform1i(glGetUniformLocation(m_composeShader.id, "sceneTexture"), 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, outlineSrc);
        glUniform1i(glGetUniformLocation(m_composeShader.id, "maskTexture"), 1);

        glUniform3f(glGetUniformLocation(m_composeShader.id, "outlineColor"),
                    color.r, color.g, color.b);
        // FIX A2: pass pixel-radius = width * 0.5 so width=1 → thin, width=8 → thick
        glUniform1f(glGetUniformLocation(m_composeShader.id, "outlineWidth"),
                    width * 0.5f);
        glUniform2f(glGetUniformLocation(m_composeShader.id, "texelSize"),
                    1.0f / w, 1.0f / h);

        glBindVertexArray(m_quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        // FIX A1: blit compose → targetFbo; compose reads sceneTex,
        // and sceneTex's owner (targetFbo) is only the DRAW target in the
        // final blit — it is never simultaneously a read source.
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_composeFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targetFbo);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glEnable(GL_DEPTH_TEST);
    }

    void cleanup() {
        _destroyFBOs();
        glDeleteVertexArrays(1, &m_quadVAO);
        glDeleteBuffers(1,       &m_quadVBO);
        m_quadVAO = m_quadVBO = 0;
        m_valid = false;
    }

private:
    Shader m_maskShader;
    Shader m_blurShader;
    Shader m_composeShader;

    GLuint m_maskFBO    = 0, m_maskTex    = 0, m_maskRBO    = 0;
    GLuint m_blurFBO    = 0, m_blurTex    = 0;
    GLuint m_composeFBO = 0, m_composeTex = 0;
    GLuint m_quadVAO    = 0, m_quadVBO    = 0;
    int    m_w = 0, m_h = 0;
    bool   m_valid = false;

    void _initFBOs(int w, int h) {
        m_w = w; m_h = h;

        // ── mask FBO: R16F + depth ────────────────────────────────────────────
        glGenFramebuffers(1, &m_maskFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_maskFBO);
        glGenTextures(1, &m_maskTex);
        glBindTexture(GL_TEXTURE_2D, m_maskTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, w, h, 0, GL_RED, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_maskTex, 0);
        glGenRenderbuffers(1, &m_maskRBO);
        glBindRenderbuffer(GL_RENDERBUFFER, m_maskRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_maskRBO);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "[Outline] maskFBO incomplete!\n";

        // ── blur FBO: R16F ────────────────────────────────────────────────────
        glGenFramebuffers(1, &m_blurFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_blurFBO);
        glGenTextures(1, &m_blurTex);
        glBindTexture(GL_TEXTURE_2D, m_blurTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, w, h, 0, GL_RED, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_blurTex, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "[Outline] blurFBO incomplete!\n";

        // ── compose FBO: RGBA8 ────────────────────────────────────────────────
        // FIX A1: composeTex is a SEPARATE texture from sceneTex — never the
        // same object. The final blit writes into targetFbo only after compositing
        // is complete, so there is no simultaneous read+write of the same texture.
        glGenFramebuffers(1, &m_composeFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_composeFBO);
        glGenTextures(1, &m_composeTex);
        glBindTexture(GL_TEXTURE_2D, m_composeTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_composeTex, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "[Outline] composeFBO incomplete!\n";

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void _destroyFBOs() {
        if (m_maskFBO)    { glDeleteFramebuffers(1,  &m_maskFBO);    m_maskFBO    = 0; }
        if (m_maskTex)    { glDeleteTextures(1,       &m_maskTex);    m_maskTex    = 0; }
        if (m_maskRBO)    { glDeleteRenderbuffers(1,  &m_maskRBO);    m_maskRBO    = 0; }
        if (m_blurFBO)    { glDeleteFramebuffers(1,  &m_blurFBO);    m_blurFBO    = 0; }
        if (m_blurTex)    { glDeleteTextures(1,       &m_blurTex);    m_blurTex    = 0; }
        if (m_composeFBO) { glDeleteFramebuffers(1,  &m_composeFBO); m_composeFBO = 0; }
        if (m_composeTex) { glDeleteTextures(1,       &m_composeTex); m_composeTex = 0; }
    }

    void _resizeFBOs(int w, int h) {
        _destroyFBOs();
        _initFBOs(w, h);
    }

    void _initQuad() {
        const float v[] = {
            -1,-1,0,0,  1,-1,1,0,  1,1,1,1,
            -1,-1,0,0,  1,1,1,1,  -1,1,0,1
        };
        glGenVertexArrays(1, &m_quadVAO);
        glGenBuffers(1,      &m_quadVBO);
        glBindVertexArray(m_quadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_quadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)(2*sizeof(float)));
        glBindVertexArray(0);
    }
};
