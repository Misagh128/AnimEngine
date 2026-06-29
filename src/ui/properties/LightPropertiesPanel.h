#pragma once
#include <imgui.h>
#include "scene/SceneNode.h"
#include "ecs/Components.h"
#include "ui/UIHelpers.h"

class LightPropertiesPanel {
public:
    void draw(SceneNode& obj) {
        LightComponent* lc = obj.getOrAdd<LightComponent>();
        ImGui::Spacing();
        UIHelpers::pushCheckboxStyle();
        ImGui::Checkbox("Enabled", &lc->on);
        UIHelpers::popCheckboxStyle();
        ImGui::ColorEdit3("Color",     &lc->color.r);
        UIHelpers::SliderFloat("Intensity", &lc->intensity, 0.0f, 20.0f);
        UIHelpers::SliderFloat("Radius",    &lc->radius,    0.1f, 50.0f);
    }
};
