#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Shader.h"
#include "WorldData.h"

// Renders an equirectangular HDRI as a fullscreen skybox using a unit cube.
class SkyboxRenderer {
public:
    bool init(const std::string& shaderDir) {
        if (!m_shader.loadFromFile(shaderDir + "skybox.vert",
                                   shaderDir + "skybox.frag")) {
            return false;
        }
        _initCube();
        return true;
    }

    // Call after main PBR pass, before unbinding the framebuffer.
    // Depth test must be GL_LEQUAL so skybox passes depth = 1.0.
    void draw(const WorldData& world, const glm::mat4& view, const glm::mat4& proj) {
        if (world.mode != SurfaceMode::EnvironmentTexture) return;
        if (!world.envTexture.loaded) return;

        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);

        m_shader.use();
        m_shader.setMat4 ("view",        view);
        m_shader.setMat4 ("projection",  proj);
        m_shader.setFloat("strength",    world.envStrength);
        m_shader.setFloat("exposure",    world.ibl.exposure);
        m_shader.setVec3 ("envRotation", glm::vec3(glm::radians(world.envRotation.x), glm::radians(world.envRotation.y), glm::radians(world.envRotation.z)));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, world.envTexture.id);
        glUniform1i(glGetUniformLocation(m_shader.id, "envMap"), 0);

        glBindVertexArray(m_vao);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindVertexArray(0);

        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
    }

    void cleanup() {
        m_shader.cleanup();
        if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
        if (m_vbo) { glDeleteBuffers(1, &m_vbo);      m_vbo = 0; }
    }

private:
    Shader  m_shader;
    GLuint  m_vao = 0;
    GLuint  m_vbo = 0;

    void _initCube() {
        // Unit cube — positions only
        float verts[] = {
            -1, -1, -1,  1, -1, -1,  1,  1, -1,  1,  1, -1, -1,  1, -1, -1, -1, -1,
            -1, -1,  1,  1, -1,  1,  1,  1,  1,  1,  1,  1, -1,  1,  1, -1, -1,  1,
            -1,  1,  1, -1,  1, -1, -1, -1, -1, -1, -1, -1, -1, -1,  1, -1,  1,  1,
             1,  1,  1,  1,  1, -1,  1, -1, -1,  1, -1, -1,  1, -1,  1,  1,  1,  1,
            -1, -1, -1,  1, -1, -1,  1, -1,  1,  1, -1,  1, -1, -1,  1, -1, -1, -1,
            -1,  1, -1,  1,  1, -1,  1,  1,  1,  1,  1,  1, -1,  1,  1, -1,  1, -1,
        };
        glGenVertexArrays(1, &m_vao);
        glGenBuffers(1, &m_vbo);
        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), nullptr);
        glBindVertexArray(0);
    }
};
