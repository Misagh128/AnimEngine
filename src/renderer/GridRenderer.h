#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>

// ─── GridRenderer ─────────────────────────────────────────────────────────────
// Infinite Blender-style grid rendered as a post-process quad.
// Shaders are loaded from the standard shaders/ directory alongside the exe.

class GridRenderer {
public:
    bool      visible      = true;
    glm::vec3 color        = glm::vec3(0x5A / 255.f, 0x5A / 255.f, 0x5A / 255.f);
    float     nearPlane    = 0.20f;
    float     farPlane     = 400.0f;
    float     cellSize     = 0.50f;
    int       subdivisions = 1;
    bool      showAxes     = true;

    bool init(const std::string& shaderDir) {
        glGenVertexArrays(1, &m_vao);
        _buildShader(shaderDir);
        std::cout << "[GridRenderer] Init OK\n";
        return m_shader != 0;
    }

    void draw(const glm::mat4& view, const glm::mat4& proj) {
        if (!visible || m_shader == 0) return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);

        glUseProgram(m_shader);
        glUniformMatrix4fv(glGetUniformLocation(m_shader, "view"),       1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(m_shader, "projection"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform1f       (glGetUniformLocation(m_shader, "near"),       nearPlane);
        glUniform1f       (glGetUniformLocation(m_shader, "far"),        farPlane);
        glUniform3fv      (glGetUniformLocation(m_shader, "gridColor"),  1, glm::value_ptr(color));
        glUniform1f       (glGetUniformLocation(m_shader, "cellSize"),   cellSize);
        glUniform1i       (glGetUniformLocation(m_shader, "subdivisions"), subdivisions);
        glUniform1i       (glGetUniformLocation(m_shader, "showAxes"),   showAxes ? 1 : 0);

        glBindVertexArray(m_vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);

        glDisable(GL_BLEND);
    }

    void cleanup() {
        if (m_vao)    { glDeleteVertexArrays(1, &m_vao); m_vao    = 0; }
        if (m_shader) { glDeleteProgram(m_shader);        m_shader = 0; }
    }

private:
    GLuint m_vao    = 0;
    GLuint m_shader = 0;

    static std::string _readFile(const std::string& path) {
        std::ifstream f(path);
        if (!f) { std::cerr << "[GridRenderer] Cannot open: " << path << "\n"; return ""; }
        std::ostringstream ss; ss << f.rdbuf(); return ss.str();
    }

    void _buildShader(const std::string& shaderDir) {
        std::string vs = _readFile(shaderDir + "grid.vert");
        std::string fs = _readFile(shaderDir + "grid.frag");
        if (vs.empty() || fs.empty()) {
            std::cerr << "[GridRenderer] Shader load failed — grid will not render\n";
            return;
        }
        auto compile = [](GLenum type, const std::string& src) -> GLuint {
            const char* c = src.c_str();
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &c, nullptr);
            glCompileShader(s);
            GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                char log[512]; glGetShaderInfoLog(s, 512, nullptr, log);
                std::cerr << "[GridRenderer] Shader error: " << log << "\n";
            }
            return s;
        };
        GLuint v = compile(GL_VERTEX_SHADER, vs);
        GLuint f = compile(GL_FRAGMENT_SHADER, fs);
        m_shader = glCreateProgram();
        glAttachShader(m_shader, v); glAttachShader(m_shader, f);
        glLinkProgram(m_shader);
        glDeleteShader(v); glDeleteShader(f);
    }
};
