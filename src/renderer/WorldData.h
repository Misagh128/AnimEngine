#pragma once
#include <glm/glm.hpp>
#include <string>
#include "Texture.h"

enum class SurfaceMode { Color, EnvironmentTexture };

struct IBLSettings {
    bool  enabled   = true;
    float intensity = 1.0f;
    float exposure  = 1.0f;
};

struct WorldData {
    SurfaceMode mode        = SurfaceMode::Color;
    glm::vec3   skyColor    = glm::vec3(0.153f, 0.153f, 0.153f);
    Texture     envTexture;
    std::string envTexturePath;
    float       envStrength = 1.0f;
    IBLSettings ibl;
    glm::vec3   envRotation = glm::vec3(0.0f); // X,Y,Z degrees
};
