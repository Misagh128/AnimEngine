#pragma once
#include <GL/glew.h>
#include <iostream>
#include <string>

inline bool checkGLError(const std::string& location) {
    bool hadError = false;
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR) {
        std::cerr << "[GL] Error 0x" << std::hex << err << std::dec
                  << " at " << location << "\n";
        hadError = true;
    }
    return hadError;
}
