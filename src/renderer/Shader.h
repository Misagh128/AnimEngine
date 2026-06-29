#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

// ─── Shader ───────────────────────────────────────────────────────────────────
// Uniform locations are cached after the first lookup per name.
// This eliminates the repeated glGetUniformLocation driver calls that occurred
// every frame for every uniform — a significant CPU→GPU roundtrip saving.
//
// Fix #12: compile/link failures now set id=0 and return false so callers
// can detect and abort instead of silently rendering garbage.

class Shader {
public:
    GLuint id = 0;

    void init(const char* vertSrc, const char* fragSrc) {
        GLuint vs = _compile(GL_VERTEX_SHADER,   vertSrc);
        GLuint fs = _compile(GL_FRAGMENT_SHADER, fragSrc);
        if (!vs || !fs) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            id = 0;
            return;
        }
        _link(vs, fs);
        m_locationCache.clear();
    }

    bool loadFromFile(const std::string& vertPath, const std::string& fragPath) {
        std::string v = _readFile(vertPath);
        std::string f = _readFile(fragPath);
        if (v.empty() || f.empty()) return false;
        GLuint vs = _compile(GL_VERTEX_SHADER,   v.c_str());
        GLuint fs = _compile(GL_FRAGMENT_SHADER, f.c_str());
        if (!vs || !fs) {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            id = 0;
            return false;
        }
        _link(vs, fs);
        m_locationCache.clear();
        return id != 0;
    }

    bool isValid() const { return id != 0; }

    void use() const {
        if (id) glUseProgram(id);
        // Silently skip if invalid — caller should have checked isValid()
    }

    // ── cached uniform setters ────────────────────────────────────────────────
    void setInt  (const char* n, int v)              const { if (id) glUniform1i (loc(n), v); }
    void setFloat(const char* n, float v)            const { if (id) glUniform1f (loc(n), v); }
    void setVec2 (const char* n, const glm::vec2& v) const { if (id) glUniform2fv(loc(n), 1, glm::value_ptr(v)); }
    void setVec3 (const char* n, const glm::vec3& v) const { if (id) glUniform3fv(loc(n), 1, glm::value_ptr(v)); }
    void setVec4 (const char* n, const glm::vec4& v) const { if (id) glUniform4fv(loc(n), 1, glm::value_ptr(v)); }
    void setMat4 (const char* n, const glm::mat4& v) const { if (id) glUniformMatrix4fv(loc(n), 1, GL_FALSE, glm::value_ptr(v)); }

    // Raw location access — use when caller already has the location or for
    // array-indexed uniforms built dynamically (e.g. "plPos[0]").
    GLint location(const char* n) const { return loc(n); }

    void cleanup() {
        if (id) { glDeleteProgram(id); id = 0; }
        m_locationCache.clear();
    }

private:
    mutable std::unordered_map<std::string, GLint> m_locationCache;

    GLint loc(const char* name) const {
        if (!id) return -1;
        auto it = m_locationCache.find(name);
        if (it != m_locationCache.end()) return it->second;
        GLint l = glGetUniformLocation(id, name);
        m_locationCache.emplace(name, l);
        return l;
    }

    static std::string _readFile(const std::string& path) {
        std::ifstream f(path);
        if (!f) { std::cerr << "[Shader] Cannot open: " << path << "\n"; return ""; }
        std::ostringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // Fix #12: returns 0 on compile failure instead of a broken shader handle
    static GLuint _compile(GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[Shader] Compile error ("
                      << (type == GL_VERTEX_SHADER ? "vert" : "frag")
                      << "): " << log << "\n";
            glDeleteShader(s);
            return 0;   // ← Fix: return 0, not a broken handle
        }
        return s;
    }

    // Fix #12: sets id=0 on link failure so isValid() returns false
    void _link(GLuint vs, GLuint fs) {
        id = glCreateProgram();
        glAttachShader(id, vs);
        glAttachShader(id, fs);
        glLinkProgram(id);
        GLint ok = 0;
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        glDeleteShader(vs);
        glDeleteShader(fs);
        if (!ok) {
            char log[1024];
            glGetProgramInfoLog(id, sizeof(log), nullptr, log);
            std::cerr << "[Shader] Link error: " << log << "\n";
            glDeleteProgram(id);
            id = 0;     // ← Fix: id=0 signals invalid shader
        }
    }
};
