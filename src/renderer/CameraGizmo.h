#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

// ─── CameraGizmo ─────────────────────────────────────────────────────────────

class CameraGizmo {
public:
    GLuint VAO = 0, VBO = 0;
    GLuint shaderProgram = 0;

    void init() { _buildGeometry(); _buildShader(); }

    void draw(const glm::vec3& pos, const glm::quat& rot,
              bool isSelected, const glm::mat4& view, const glm::mat4& proj)
    {
        glUseProgram(shaderProgram);
        glDisable(GL_DEPTH_TEST);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), pos)
                        * glm::mat4_cast(rot);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram,"model"),1,GL_FALSE,glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram,"view"), 1,GL_FALSE,glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram,"proj"), 1,GL_FALSE,glm::value_ptr(proj));

        glm::vec3 col = isSelected
            ? glm::vec3(0.9f, 0.5f, 0.1f)
            : glm::vec3(0.4f, 0.9f, 0.5f);
        glUniform3fv(glGetUniformLocation(shaderProgram,"color"),1,glm::value_ptr(col));

        glBindVertexArray(VAO);
        glLineWidth(isSelected ? 2.0f : 1.5f);
        glDrawArrays(GL_LINES, 0, m_vertCount);
        glLineWidth(1.0f);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
    }

    void cleanup() {
        glDeleteVertexArrays(1,&VAO);
        glDeleteBuffers(1,&VBO);
        glDeleteProgram(shaderProgram);
    }

private:
    int m_vertCount = 0;

    void _buildGeometry() {
        std::vector<float> v;
        auto ln = [&](glm::vec3 a, glm::vec3 b){
            v.insert(v.end(),{a.x,a.y,a.z,b.x,b.y,b.z});
        };

        float bw=0.20f, bh=0.13f, bd=0.18f;
        glm::vec3 b0(-bw,-bh,0), b1(bw,-bh,0), b2(bw,bh,0), b3(-bw,bh,0);
        glm::vec3 b4(-bw,-bh,-bd),b5(bw,-bh,-bd),b6(bw,bh,-bd),b7(-bw,bh,-bd);
        ln(b0,b1);ln(b1,b2);ln(b2,b3);ln(b3,b0);
        ln(b4,b5);ln(b5,b6);ln(b6,b7);ln(b7,b4);
        ln(b0,b4);ln(b1,b5);ln(b2,b6);ln(b3,b7);

        float fw=0.28f, fh=0.18f, fd=0.28f;
        glm::vec3 apex(0,0,0);
        glm::vec3 f0(-fw,-fh,fd), f1(fw,-fh,fd),
                  f2(fw, fh,fd), f3(-fw, fh,fd);
        ln(apex,f0); ln(apex,f1); ln(apex,f2); ln(apex,f3);
        ln(f0,f1);   ln(f1,f2);   ln(f2,f3);   ln(f3,f0);

        float tw=0.10f, th=0.10f;
        glm::vec3 tl(-tw, bh, -bd*0.4f);
        glm::vec3 tr( tw, bh, -bd*0.4f);
        glm::vec3 tt( 0,  bh+th*1.5f, -bd*0.4f);
        ln(tl,tr); ln(tr,tt); ln(tt,tl);

        // ln(glm::vec3(0,0,0), glm::vec3(0,0,fd));

        m_vertCount = (int)(v.size()/3);
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(float),v.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),(void*)0);
        glBindVertexArray(0);
    }

    void _buildShader() {
        const char* vs=R"(#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 model,view,proj;
void main(){gl_Position=proj*view*model*vec4(aPos,1.0);})";
        const char* fs=R"(#version 330 core
out vec4 c; uniform vec3 color;
void main(){c=vec4(color,1.0);})";
        auto cmp=[](GLenum t,const char* s){
            GLuint sh=glCreateShader(t);
            glShaderSource(sh,1,&s,nullptr);
            glCompileShader(sh); return sh;};
        GLuint vs2=cmp(GL_VERTEX_SHADER,vs), fs2=cmp(GL_FRAGMENT_SHADER,fs);
        shaderProgram=glCreateProgram();
        glAttachShader(shaderProgram,vs2);
        glAttachShader(shaderProgram,fs2);
        glLinkProgram(shaderProgram);
        glDeleteShader(vs2); glDeleteShader(fs2);
    }
};
