#pragma once
#include <GL/glew.h>
#include <string>
#include <iostream>
#include <fstream>
#include <stb_image.h>

class Texture {
public:
    GLuint id       = 0;
    bool   loaded   = false;
    std::string path;

    bool load(const std::string& filePath) {
        if (id) {
            glDeleteTextures(1, &id);
            id = 0;
        }

        std::ifstream testFile(filePath);
        if (!testFile.good()) {
            std::cerr << "File not found: " << filePath << "\n";
            loaded = false;
            return false;
        }
        testFile.close();

        stbi_set_flip_vertically_on_load(true);
        int w, h, channels;
        unsigned char* data = stbi_load(filePath.c_str(), &w, &h, &channels, 0);
        if (!data) {
            std::cerr << "stbi failed: " << stbi_failure_reason() << "\n";
            loaded = false;
            return false;
        }

        // Map stb channels to correct GL formats and sized internal formats
        GLenum dataFormat = GL_RGB;
        GLenum internalFormat = GL_RGB8;
        if (channels == 1)       { dataFormat = GL_RED;  internalFormat = GL_R8;  }
        else if (channels == 2)  { dataFormat = GL_RG;   internalFormat = GL_RG8; }
        else if (channels == 3)  { dataFormat = GL_RGB;  internalFormat = GL_RGB8; }
        else if (channels == 4)  { dataFormat = GL_RGBA; internalFormat = GL_RGBA8; }
        else {
            stbi_image_free(data);
            std::cerr << "Unsupported image channels: " << channels << "\n";
            loaded = false;
            return false;
        }

        // Ensure correct row alignment for non-4-byte row sizes
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, dataFormat, GL_UNSIGNED_BYTE, data);

        // Check for GL errors immediately after upload to avoid driver issues
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            std::cerr << "glTexImage2D error: " << err << "\n";
            stbi_image_free(data);
            loaded = false;
            // Restore default alignment before returning
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            return false;
        }

        glGenerateMipmap(GL_TEXTURE_2D);

        // Restore default alignment
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
        path   = filePath;
        loaded = true;

        std::cout << "[Texture] Loaded: " << filePath << " (" << w << "x" << h << ")\n";
        return true;
    }

    void bind(GLuint slot = 0) const {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, id);
    }

    void cleanup() {
        if (id) {
            glDeleteTextures(1, &id);
            id = 0;
        }
        loaded = false;
        path   = "";
    }
};