#pragma once
#include <imgui.h>
#include "scene/SceneNode.h"
#include "ecs/Components.h"

class CameraPropertiesPanel {
public:
    void draw(SceneNode& obj) {
        CameraComponent* cc = obj.getOrAdd<CameraComponent>();
        ImGui::Spacing();
        UIHelpers::SliderFloat("FOV",      &cc->fov,      10.0f, 170.0f, "%.1f deg");
        UIHelpers::SliderFloat("Near Clip",&cc->nearClip,  0.01f, 10.0f,  "%.3f");
        UIHelpers::SliderFloat("Far Clip", &cc->farClip,  10.0f, 5000.0f, "%.0f");
    }
};
