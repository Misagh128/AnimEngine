#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <random>
#include <algorithm>
#include <iostream>

// ─── SSAO ─────────────────────────────────────────────────────────────────────
// Manages:
//   • A hemisphere sample kernel (view-space)
//   • A 4×4 tiling noise texture (rotates the kernel per pixel)
//   • ssaoFBO  → raw occlusion texture  (R16F)
//   • blurFBO  → blurred occlusion texture (R16F)
class SSAO {
public:
    // ── settings (exposed to UI) ──────────────────────
    bool  enabled    = true;
    int   kernelSize = 32;      // samples per pixel  (8 / 16 / 32 / 64)
    float radius     = 0.5f;    // hemisphere radius in view-space units
    float bias       = 0.020f;  // prevents self-occlusion acne
    float power      = 2.0f;    // contrast boost
    bool  blur       = true;    // box-blur to smooth noise

    // Set to true from UI when kernelSize changes; cleared after rebuild.
    bool kernelDirty = false;

    // ── GL resources ─────────────────────────────────
    GLuint ssaoFBO    = 0;
    GLuint blurFBO    = 0;
    GLuint ssaoTex    = 0;   // raw SSAO   (R16F)
    GLuint blurTex    = 0;   // blurred    (R16F)
    GLuint noiseTex   = 0;   // 4×4 noise

    int width  = 0;
    int height = 0;

    std::vector<glm::vec3> kernel;

    void init(int w, int h) {
        width  = w;
        height = h;
        generateKernel();
        generateNoise();
        createFBOs(w, h);
    }

    void resize(int w, int h) {
        if (w == width && h == height) return;
        destroyFBOs();
        width  = w;
        height = h;
        createFBOs(w, h);
    }

    // Bind the final occlusion texture (blurred if enabled, raw otherwise)
    void bindResult(GLuint slot) const {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, blur ? blurTex : ssaoTex);
    }

    void bindNoise(GLuint slot) const {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
    }

    void bindRaw(GLuint slot) const {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, ssaoTex);
    }

    void bindSSAOFBO() {
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void bindBlurFBO() {
        glBindFramebuffer(GL_FRAMEBUFFER, blurFBO);
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void unbindFBO() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void cleanup() {
        destroyFBOs();
        if (noiseTex) { glDeleteTextures(1, &noiseTex); noiseTex = 0; }
    }

    // Upload kernel array to a shader uniform.
    // Rebuilds the kernel first if kernelDirty is set (e.g. from UI change).
    void uploadKernel(GLuint shaderID) {
        if (kernelDirty) {
            generateKernel();
            kernelDirty = false;
        }
        for (int i = 0; i < (int)kernel.size(); i++) {
            std::string name = "samples[" + std::to_string(i) + "]";
            glUniform3fv(glGetUniformLocation(shaderID, name.c_str()),
                         1, glm::value_ptr(kernel[i]));
        }
        glUniform1i(glGetUniformLocation(shaderID, "kernelSize"), (int)kernel.size());
    }

private:
    // ── kernel generation ─────────────────────────────
    // Fix #8: Was hardcoded to 64 samples regardless of the kernelSize
    // setting. The UI allowed choosing 8/16/32/64 but the actual kernel
    // always had 64 elements, so changing the setting had no effect on
    // performance or quality. Now uses kernelSize and re-seeds so results
    // are reproducible but vary per kernel size.
    void generateKernel() {
        std::uniform_real_distribution<float> rnd(0.0f, 1.0f);
        std::default_random_engine            gen(42);

        // Clamp to supported range — shader array must match MAX below
        kernelSize = std::clamp(kernelSize, 8, 64);

        kernel.clear();
        kernel.reserve(kernelSize);
        for (int i = 0; i < kernelSize; i++) {
            glm::vec3 s(
                rnd(gen) * 2.0f - 1.0f,
                rnd(gen) * 2.0f - 1.0f,
                rnd(gen)               // hemisphere: z always positive
            );
            s = glm::normalize(s);
            s *= rnd(gen);

            // Accelerating interpolation — more samples close to origin
            float scale = float(i) / float(kernelSize);
            scale = glm::mix(0.1f, 1.0f, scale * scale);
            s *= scale;
            kernel.push_back(s);
        }
    }

    // ── 4×4 noise texture ─────────────────────────────
    void generateNoise() {
        std::uniform_real_distribution<float> rnd(0.0f, 1.0f);
        std::default_random_engine            gen(7);

        std::vector<glm::vec3> noiseData(16);
        for (auto& n : noiseData)
            n = glm::vec3(rnd(gen) * 2.0f - 1.0f,
                          rnd(gen) * 2.0f - 1.0f,
                          0.0f);   // rotation around z-axis only

        glGenTextures(1, &noiseTex);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 4, 4, 0,
                     GL_RGB, GL_FLOAT, noiseData.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    // ── FBO helpers ───────────────────────────────────
    void createFBOs(int w, int h) {
        auto makeR8FBO = [&](GLuint& fbo, GLuint& tex) {
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);

            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, w, h, 0,
                         GL_RED, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D, tex, 0);

            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                std::cerr << "SSAO FBO not complete!\n";

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        };

        makeR8FBO(ssaoFBO, ssaoTex);
        makeR8FBO(blurFBO, blurTex);
    }

    void destroyFBOs() {
        if (ssaoFBO) { glDeleteFramebuffers(1, &ssaoFBO); ssaoFBO = 0; }
        if (blurFBO) { glDeleteFramebuffers(1, &blurFBO); blurFBO = 0; }
        if (ssaoTex) { glDeleteTextures(1,    &ssaoTex);  ssaoTex = 0; }
        if (blurTex) { glDeleteTextures(1,    &blurTex);  blurTex = 0; }
    }
};
