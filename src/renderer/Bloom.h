#pragma once
#include <GL/glew.h>
#include <iostream>
#include <algorithm>
#include "Shader.h"
#include "Framebuffer.h"
#include "FullscreenQuad.h"
#include "Material.h"

// ─── Bloom ────────────────────────────────────────────────────────────────────
// Three-pass bloom: threshold extraction → ping-pong blur → additive composite.
//
// FIX (A4): The previous code selected the composite source buffer via
// `m_pingTex[!horizontal ? 1 : 0]`, where `horizontal` was the post-loop value.
// For odd pass counts the result was the wrong (unfinished) buffer.
// Now we track `lastWritten` explicitly: after `passes*2` blur iterations,
// lastWritten is the index of the FBO that received the final blur output.
// The composite reads m_pingTex[lastWritten].
//
// FIX (B10/prev): sceneFBO is cached — rebuilt only when tex ID or size changes,
// not every frame.

class Bloom {
public:
    bool init(const std::string& shaderDir) {
        if (!m_threshold.loadFromFile(shaderDir+"quad.vert", shaderDir+"bloom_threshold.frag")) {
            std::cerr << "[Bloom] threshold shader failed\n"; return false;
        }
        if (!m_blur.loadFromFile(shaderDir+"quad.vert", shaderDir+"bloom_blur.frag")) {
            std::cerr << "[Bloom] blur shader failed\n"; return false;
        }
        if (!m_composite.loadFromFile(shaderDir+"quad.vert", shaderDir+"bloom_composite.frag")) {
            std::cerr << "[Bloom] composite shader failed\n"; return false;
        }
        _createPingPong(800, 600);
        m_quad.init();
        return true;
    }

    // Cache the scene FBO — rebuild only when texture ID or size changes.
    void setSceneTexture(GLuint tex, int w, int h) {
        if (tex == m_cachedSceneTex && w == m_sceneW && h == m_sceneH && m_sceneFBO)
            return;

        if (m_sceneFBO)      { glDeleteFramebuffers(1,  &m_sceneFBO);      m_sceneFBO      = 0; }
        if (m_sceneDepthRBO) { glDeleteRenderbuffers(1, &m_sceneDepthRBO); m_sceneDepthRBO = 0; }

        glGenFramebuffers(1, &m_sceneFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_sceneFBO);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

        glGenRenderbuffers(1, &m_sceneDepthRBO);
        glBindRenderbuffer(GL_RENDERBUFFER, m_sceneDepthRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                  GL_RENDERBUFFER, m_sceneDepthRBO);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "[Bloom] sceneFBO not complete!\n";

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        m_cachedSceneTex = tex;
        m_sceneW         = w;
        m_sceneH         = h;
    }

    void apply(const BloomSettings& s, GLuint sceneTex, int w, int h) {
        if (!s.enabled) return;
        _resize(w, h);
        glDisable(GL_DEPTH_TEST);

        // Pass 1: threshold
        glBindFramebuffer(GL_FRAMEBUFFER, m_pingPong[0]);
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT);
        m_threshold.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex);
        m_threshold.setInt  ("scene",     0);
        m_threshold.setFloat("threshold", s.threshold);
        m_quad.draw();

        // Pass 2: ping-pong blur
        // FIX A4: track lastWritten explicitly so composite always uses the
        // correct (final) blur output regardless of whether passes is odd/even.
        const int passes = std::max(1, s.passes);
        const float radius = std::max(0.5f, s.radius);
        int src = 0;   // pingPong[0] holds the threshold output — read from it first
        int dst = 1;
        for (int i = 0; i < passes * 2; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, m_pingPong[dst]);
            glViewport(0, 0, w, h);
            m_blur.use();
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_pingTex[src]);
            m_blur.setInt  ("image",       0);
            const bool horizontal = (i % 2 == 0);
            m_blur.setFloat("texelSize.x", horizontal ? radius / (float)w : 0.0f);
            m_blur.setFloat("texelSize.y", horizontal ? 0.0f : radius / (float)h);
            m_blur.setInt  ("horizontal",  horizontal ? 1 : 0);
            m_quad.draw();
            std::swap(src, dst);
        }
        // After the loop, `src` is the index that was written to last
        // (swap happened after the last write, so src = previous dst = lastWritten).
        const int lastWritten = src;

        // Pass 3: composite bloom onto scene texture via sceneFBO
        glBindFramebuffer(GL_FRAMEBUFFER, m_compositeFBO);
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT);
        m_composite.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex);
        m_composite.setInt  ("scene",     0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, m_pingTex[lastWritten]);
        m_composite.setInt  ("bloomTex",  1);
        m_composite.setFloat("intensity", s.intensity);
        m_quad.draw();

        // Blit composite result into sceneTex via sceneFBO
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_compositeFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_sceneFBO);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glEnable(GL_DEPTH_TEST);
    }

    void cleanup() {
        m_threshold.cleanup(); m_blur.cleanup(); m_composite.cleanup();
        _deletePingPong();
        if (m_compositeFBO)  { glDeleteFramebuffers(1,   &m_compositeFBO);  m_compositeFBO  = 0; }
        if (m_compositeTex)  { glDeleteTextures(1,        &m_compositeTex);  m_compositeTex  = 0; }
        if (m_sceneFBO)      { glDeleteFramebuffers(1,   &m_sceneFBO);      m_sceneFBO      = 0; }
        if (m_sceneDepthRBO) { glDeleteRenderbuffers(1,  &m_sceneDepthRBO); m_sceneDepthRBO = 0; }
        m_cachedSceneTex = 0; m_sceneW = 0; m_sceneH = 0;
    }

private:
    Shader         m_threshold, m_blur, m_composite;
    FullscreenQuad m_quad;
    GLuint         m_pingPong[2]    = {0, 0};
    GLuint         m_pingTex[2]     = {0, 0};
    GLuint         m_compositeFBO   = 0;
    GLuint         m_compositeTex   = 0;
    GLuint         m_sceneFBO       = 0;
    GLuint         m_sceneDepthRBO  = 0;
    GLuint         m_cachedSceneTex = 0;
    int            m_sceneW = 0, m_sceneH = 0;
    int            m_w = 0, m_h = 0;

    void _resize(int w, int h) {
        if (w == m_w && h == m_h) return;
        _deletePingPong();
        if (m_compositeFBO) { glDeleteFramebuffers(1, &m_compositeFBO); m_compositeFBO = 0; }
        if (m_compositeTex) { glDeleteTextures(1,     &m_compositeTex); m_compositeTex = 0; }
        _createPingPong(w, h);
        m_w = w; m_h = h;
        m_sceneW = 0; m_sceneH = 0; // force sceneFBO rebuild
    }

    void _createPingPong(int w, int h) {
        for (int i = 0; i < 2; i++) {
            glGenFramebuffers(1, &m_pingPong[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, m_pingPong[i]);
            glGenTextures(1, &m_pingTex[i]);
            glBindTexture(GL_TEXTURE_2D, m_pingTex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D, m_pingTex[i], 0);
        }
        glGenFramebuffers(1, &m_compositeFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_compositeFBO);
        glGenTextures(1, &m_compositeTex);
        glBindTexture(GL_TEXTURE_2D, m_compositeTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, m_compositeTex, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        m_w = w; m_h = h;
    }

    void _deletePingPong() {
        for (int i = 0; i < 2; i++) {
            if (m_pingPong[i]) { glDeleteFramebuffers(1, &m_pingPong[i]); m_pingPong[i] = 0; }
            if (m_pingTex[i])  { glDeleteTextures(1,     &m_pingTex[i]);  m_pingTex[i]  = 0; }
        }
    }
};
