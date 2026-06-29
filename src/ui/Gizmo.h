#pragma once
#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

class Gizmo {
public:
    ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE;
    ImGuizmo::MODE      mode      = ImGuizmo::LOCAL;

    void beginFrame(ImVec2 vpPos, ImVec2 vpSize) {
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::BeginFrame();
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(vpPos.x, vpPos.y, vpSize.x, vpSize.y);
    }

    bool draw(glm::mat4& modelMatrix,
              const glm::mat4& view,
              const glm::mat4& projection)
    {
        return ImGuizmo::Manipulate(
            glm::value_ptr(view),
            glm::value_ptr(projection),
            operation, mode,
            glm::value_ptr(modelMatrix)
        );
    }

    void drawControls() {
        if (ImGui::RadioButton("Move (G)",   operation == ImGuizmo::TRANSLATE))
            operation = ImGuizmo::TRANSLATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Rotate (R)", operation == ImGuizmo::ROTATE))
            operation = ImGuizmo::ROTATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Scale (S)",  operation == ImGuizmo::SCALE))
            operation = ImGuizmo::SCALE;
    }
};