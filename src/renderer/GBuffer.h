#pragma once
#include <GL/glew.h>
#include <iostream>

// ─── GBuffer ──────────────────────────────────────────────────────────────────
// Stores the data SSAO needs:
//   attachment 0 → view-space normals   (RGB16F)
//   depth         → depth renderbuffer  (DEPTH24)
//
// We don't need a full G-Buffer (no albedo/position here) because:
//   • Position is reconstructed from depth + inverse projection in the SSAO shader.
//   • Albedo is handled by the normal PBR pass.
class GBuffer {
public:
    GLuint fbo        = 0;
    GLuint normalTex  = 0;   // view-space normals (RGB16F)
    GLuint depthTex   = 0;   // depth texture (DEPTH24) — shared with SSAO shader
    int    width      = 0;
    int    height     = 0;

    void init(int w, int h) {
        width  = w;
        height = h;
        createBuffers(w, h);
    }

    void resize(int w, int h) {
        if (w == width && h == height) return;
        cleanup();
        width  = w;
        height = h;
        createBuffers(w, h);
    }

    void bind() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void unbind() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void cleanup() {
        if (fbo)       { glDeleteFramebuffers(1,  &fbo);       fbo       = 0; }
        if (normalTex) { glDeleteTextures(1,       &normalTex); normalTex = 0; }
        if (depthTex)  { glDeleteTextures(1,       &depthTex);  depthTex  = 0; }
    }

private:
    void createBuffers(int w, int h) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        // ── view-space normals ────────────────────────
        glGenTextures(1, &normalTex);
        glBindTexture(GL_TEXTURE_2D, normalTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, normalTex, 0);

        // ── depth texture (readable in SSAO shader) ───
        glGenTextures(1, &depthTex);
        glBindTexture(GL_TEXTURE_2D, depthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTex, 0);

        GLenum drawBufs[] = { GL_COLOR_ATTACHMENT0 };
        glDrawBuffers(1, drawBufs);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "GBuffer FBO not complete!\n";

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
};
