#pragma once
#include <GL/glew.h>
#include <iostream>

class Framebuffer {
public:

    GLuint fbo      = 0;
    GLuint texture  = 0;
    GLuint rbo      = 0;

    GLuint msaaFbo  = 0;
    GLuint msaaRbo  = 0; // color
    GLuint msaaDepth= 0; // depth

    int  width      = 0;
    int  height     = 0;
    bool msaaEnabled= true;
    int  samples    = 8;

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

        glBindFramebuffer(GL_FRAMEBUFFER, msaaEnabled ? msaaFbo : fbo);
        glViewport(0, 0, width, height);
    }

    void unbind() {
        if (msaaEnabled) {

            glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
            glBlitFramebuffer(
                0, 0, width, height,
                0, 0, width, height,
                GL_COLOR_BUFFER_BIT, GL_NEAREST
            );
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void setMSAA(bool enabled) {
        msaaEnabled = enabled;
    }

    void cleanup() {
        if (fbo)       { glDeleteFramebuffers(1,  &fbo);       fbo       = 0; }
        if (texture)   { glDeleteTextures(1,       &texture);   texture   = 0; }
        if (rbo)       { glDeleteRenderbuffers(1,  &rbo);       rbo       = 0; }
        if (msaaFbo)   { glDeleteFramebuffers(1,  &msaaFbo);   msaaFbo   = 0; }
        if (msaaRbo)   { glDeleteRenderbuffers(1, &msaaRbo);   msaaRbo   = 0; }
        if (msaaDepth) { glDeleteRenderbuffers(1, &msaaDepth); msaaDepth = 0; }
    }

private:
    void createBuffers(int w, int h) {

        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        // Use sized internal format for clarity and compatibility
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

        glGenRenderbuffers(1, &rbo);
        glBindRenderbuffer(GL_RENDERBUFFER, rbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "Framebuffer not complete!\n";

        // ─── MSAA FBO ─────────────────────────────────
        glGenFramebuffers(1, &msaaFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo);

        glGenRenderbuffers(1, &msaaRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, msaaRbo);
        // Use sized internal format for MSAA color renderbuffer
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGB8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaRbo);

        glGenRenderbuffers(1, &msaaDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, msaaDepth);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, msaaDepth);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "MSAA Framebuffer not complete!\n";

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
};