#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <iostream>

// ─── ShadowMap ────────────────────────────────────────────────────────────────
// Fix #3: orthoSize is no longer a hardcoded constant.
// update() now accepts a list of scene AABBs and fits the shadow frustum
// tightly around visible geometry, so large scenes don't lose shadow coverage.

class ShadowMap {
public:
    GLuint fbo     = 0;
    GLuint texture = 0;

    int   resolution = 4096;
    float nearPlane  = 0.1f;
    float farPlane   = 200.0f;   // raised — scene-fitted so this is a fallback

    bool  enabled    = true;
    int   pcfRadius  = 2;
    float bias       = 0.003f;

    glm::mat4 lightSpaceMatrix = glm::mat4(1.0f);

    void init() { createBuffers(); }

    void resize(int res) {
        if (res == resolution) return;
        cleanup();
        resolution = res;
        createBuffers();
    }

    void bindForWrite() {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, resolution, resolution);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 4.0f);
    }

    void unbindWrite() {
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void bindTexture(GLuint slot) const {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, texture);
    }

    // ── Fix #3: scene-fitting update ─────────────────────────────────────────
    // sceneBoundsMin/Max: the world-space AABB of all visible meshes.
    // Falls back to orthoSize=10 if the scene is empty.
    void update(const glm::vec3& lightDir,
                const glm::vec3& sceneBoundsMin,
                const glm::vec3& sceneBoundsMax)
    {
        glm::vec3 dir = glm::normalize(lightDir);

        // Compute scene center and radius from AABB
        glm::vec3 center = (sceneBoundsMin + sceneBoundsMax) * 0.5f;
        glm::vec3 ext    = (sceneBoundsMax - sceneBoundsMin) * 0.5f;
        float     radius = glm::length(ext);
        if (radius < 1.0f) radius = 10.0f; // fallback for empty/tiny scene

        // Build a light-view that looks at the scene center from the correct dir
        glm::vec3 up = (glm::abs(glm::dot(dir, glm::vec3(0,1,0))) > 0.999f)
                       ? glm::vec3(0,0,1) : glm::vec3(0,1,0);
        glm::vec3 lightPos = center - dir * (radius + nearPlane);
        glm::mat4 lightView = glm::lookAt(lightPos, center, up);

        // Tight ortho frustum fitted to the scene sphere
        float hs = radius * 1.05f; // 5% padding
        glm::mat4 lightProj = glm::ortho(-hs, hs, -hs, hs, nearPlane, radius * 2.0f + nearPlane);

        lightSpaceMatrix = lightProj * lightView;
    }

    // Legacy overload: single scene center, fixed orthoSize for back-compat
    void update(const glm::vec3& lightDir, const glm::vec3& sceneCenter) {
        constexpr float defaultRadius = 10.0f;
        update(lightDir,
               sceneCenter - glm::vec3(defaultRadius),
               sceneCenter + glm::vec3(defaultRadius));
    }

    void cleanup() {
        if (fbo)     { glDeleteFramebuffers(1, &fbo);    fbo     = 0; }
        if (texture) { glDeleteTextures(1,   &texture);  texture = 0; }
    }

private:
    void createBuffers() {
        glGenFramebuffers(1, &fbo);

        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
                     resolution, resolution, 0,
                     GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texture, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cerr << "[ShadowMap] FBO not complete!\n";

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
};
