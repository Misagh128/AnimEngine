#pragma once
#include "Texture.h"
#include <glm/glm.hpp>
#include <string>

enum class BaseColorMode {
    Color        = 0,
    ImageTexture = 1,
    Emission     = 2
};

enum class ORMMode {
    Packed   = 0,
    Separate = 1
};

struct Material {
    std::string   name     = "Material";

    BaseColorMode mode      = BaseColorMode::Color;
    glm::vec3     color     = glm::vec3(1.0f);
    float         metallic  = 0.0f;
    float         roughness = 0.5f;

    // Emission
    glm::vec3     emissionColor    = glm::vec3(1.0f);
    float         emissionStrength = 1.0f;

    // Textures
    Texture albedoTex;
    Texture normalTex;

    // ORM
    ORMMode ormMode  = ORMMode::Separate;
    Texture ormTex;
    Texture aoTex;
    Texture roughnessTex;
    Texture metallicTex;

    bool isEmissive() const { return mode == BaseColorMode::Emission; }

    std::string texName(const Texture& t) const {
        if (t.path.empty()) return "None";
        size_t pos = t.path.find_last_of("/\\");
        return (pos == std::string::npos) ? t.path : t.path.substr(pos + 1);
    }

    std::string textureName()      const { return texName(albedoTex);    }
    std::string normalMapName()    const { return texName(normalTex);    }
    std::string ormMapName()       const { return texName(ormTex);       }
    std::string aoMapName()        const { return texName(aoTex);        }
    std::string roughnessMapName() const { return texName(roughnessTex); }
    std::string metallicMapName()  const { return texName(metallicTex);  }
};

// Bloom post-process settings
struct BloomSettings {
    bool  enabled   = false;
    float threshold = 1.0f;   // brightness threshold to start blooming
    float intensity = 0.8f;   // bloom mix strength
    float radius    = 4.0f;   // blur spread (pixels)
    int   passes    = 5;      // number of blur passes
};
