#pragma once
#include <glm/glm.hpp>

struct DirectionalLight {
    glm::vec3 direction = glm::normalize(glm::vec3(-0.5f, -1.0f, -0.5f));
    glm::vec3 color     = glm::vec3(1.0f);
    float     intensity = 3.0f;
    bool      enabled   = true;
};

struct LightingData {
    DirectionalLight sun;
    float            ambientIntensity = 0.03f;
};