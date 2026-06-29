#pragma once
#include "ui/UIHelpers.h"
#include <imgui.h>
#include "renderer/Light.h"

class LightPanel {
public:
    void draw(LightingData& data) {
        ImGui::Begin("Lighting");

        ImGui::SeparatorText("Sun Light");
        UIHelpers::pushCheckboxStyle();
            ImGui::Checkbox("Enabled##sun",      &data.sun.enabled);
            UIHelpers::popCheckboxStyle();
        if (data.sun.enabled) {
            UIHelpers::DragFloat3("Direction",   &data.sun.direction.x, 0.01f, -1.0f, 1.0f);
            data.sun.direction = glm::normalize(data.sun.direction);
            ImGui::ColorEdit3("Color##sun",  &data.sun.color.r);
            UIHelpers::SliderFloat("Intensity##sun", &data.sun.intensity, 0.0f, 10.0f);
        }

        ImGui::Spacing();
        ImGui::SeparatorText("Ambient");
        UIHelpers::SliderFloat("Intensity##amb", &data.ambientIntensity, 0.0f, 1.0f);

        ImGui::End();
    }
};