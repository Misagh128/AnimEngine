#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <cmath>

// ─── LightGizmo ───────────────────────────────────────────────────────────────
// Renders a wireframe lamp icon for PointLight scene nodes.
// Shape: a circle (halo) + 8 radiating spokes — similar to Blender's point lamp.

class LightGizmo {
public:
    GLuint VAO = 0, VBO = 0;
    GLuint shaderProgram = 0;
    int    vertexCount   = 0;

    void init() {
        _buildGeometry();
        _buildShader();
    }

    void draw(const glm::vec3& pos,
              const glm::vec3& color,
              const glm::mat4& view,
              const glm::mat4& proj)
    {
        glUseProgram(shaderProgram);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), pos);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"),      1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"),       1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3fv      (glGetUniformLocation(shaderProgram, "lineColor"),  1, glm::value_ptr(color));

        glLineWidth(1.4f);
        glBindVertexArray(VAO);
        glDrawArrays(GL_LINES, 0, vertexCount);
        glBindVertexArray(0);
        glLineWidth(1.0f);
    }

    void cleanup() {
        if (VAO) glDeleteVertexArrays(1, &VAO);
        if (VBO) glDeleteBuffers(1, &VBO);
        if (shaderProgram) glDeleteProgram(shaderProgram);
    }

private:
    // Circle radius and spoke lengths
    static constexpr float kCircleR  = 0.14f;
    static constexpr float kSpokeIn  = 0.17f;  // inner end of spoke
    static constexpr float kSpokeOut = 0.26f;  // outer end of spoke
    static constexpr int   kCircleSeg = 32;
    static constexpr int   kSpokes    = 8;

    void _buildGeometry() {
        std::vector<float> verts;
        verts.reserve((kCircleSeg + kSpokes) * 6);

        // ── halo circle (XZ plane) ────────────────────────────────────────────
        for (int i = 0; i < kCircleSeg; i++) {
            float a0 = 2.0f * glm::pi<float>() * (float)i       / kCircleSeg;
            float a1 = 2.0f * glm::pi<float>() * (float)(i + 1) / kCircleSeg;
            verts.push_back(kCircleR * std::cos(a0)); verts.push_back(0.0f); verts.push_back(kCircleR * std::sin(a0));
            verts.push_back(kCircleR * std::cos(a1)); verts.push_back(0.0f); verts.push_back(kCircleR * std::sin(a1));
        }

        // ── radiating spokes ──────────────────────────────────────────────────
        for (int i = 0; i < kSpokes; i++) {
            float a = 2.0f * glm::pi<float>() * (float)i / kSpokes;
            float cx = std::cos(a), cz = std::sin(a);
            verts.push_back(kSpokeIn  * cx); verts.push_back(0.0f); verts.push_back(kSpokeIn  * cz);
            verts.push_back(kSpokeOut * cx); verts.push_back(0.0f); verts.push_back(kSpokeOut * cz);
        }

        vertexCount = (int)(verts.size() / 3);

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }

    void _buildShader() {
        const char* vs = R"(
            #version 330 core
            layout(location = 0) in vec3 aPos;
            uniform mat4 model, view, projection;
            void main() {
                gl_Position = projection * view * model * vec4(aPos, 1.0);
            }
        )";
        const char* fs = R"(
            #version 330 core
            out vec4 FragColor;
            uniform vec3 lineColor;
            void main() { FragColor = vec4(lineColor, 1.0); }
        )";
        auto compile = [](GLenum type, const char* src) {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            return s;
        };
        GLuint v = compile(GL_VERTEX_SHADER, vs);
        GLuint f = compile(GL_FRAGMENT_SHADER, fs);
        shaderProgram = glCreateProgram();
        glAttachShader(shaderProgram, v); glAttachShader(shaderProgram, f);
        glLinkProgram(shaderProgram);
        glDeleteShader(v); glDeleteShader(f);
    }
};
