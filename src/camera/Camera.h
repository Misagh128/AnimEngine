#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <algorithm>

class Camera {
public:
    glm::vec3 position    = glm::vec3(0.0f, 0.0f, 3.0f);
    glm::vec3 front       = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up          = glm::vec3(0.0f, 1.0f,  0.0f);

    float speed           = 5.0f;
    float sensitivity     = 0.08f;
    float smoothness      = 14.0f;

    float fov             = 45.0f;
    float targetFov       = 45.0f;
    float zoomSpeed       = 3.0f;
    float zoomSmoothness  = 16.0f;
    float fovMin          = 10.0f;
    float fovMax          = 90.0f;

    void processKeyboard(GLFWwindow* window, float dt) {
        glm::vec3 targetVel = glm::vec3(0.0f);
        glm::vec3 right     = glm::normalize(glm::cross(front, up));

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) targetVel += front;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) targetVel -= front;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) targetVel -= right;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) targetVel += right;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) targetVel += up;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) targetVel -= up;

        if (glm::length(targetVel) > 0.0f)
            targetVel = glm::normalize(targetVel) * speed;

        float t  = 1.0f - glm::exp(-smoothness * dt);
        velocity = glm::mix(velocity, targetVel, t);
        position += velocity * dt;

        float zt = 1.0f - glm::exp(-zoomSmoothness * dt);
        fov = glm::mix(fov, targetFov, zt);
    }

    void processMouse(double xpos, double ypos) {
        if (firstMouse) { lastX = (float)xpos; lastY = (float)ypos; firstMouse = false; }
        float xOff = ((float)xpos - lastX) * sensitivity;
        float yOff = (lastY - (float)ypos) * sensitivity;
        lastX = (float)xpos; lastY = (float)ypos;
        yaw   += xOff;
        pitch  = std::clamp(pitch + yOff, -89.0f, 89.0f);
        _updateFront();
    }

    void processScroll(float y) {
        targetFov = std::clamp(targetFov - y * zoomSpeed, fovMin, fovMax);
    }

    void resetFirstMouse() { firstMouse = true; velocity = glm::vec3(0); }

    glm::mat4 getView() const { return glm::lookAt(position, position + front, up); }

    glm::mat4 getProjection(float aspect, float nearClip = 0.1f, float farClip = 1000.0f) const {
        return glm::perspective(glm::radians(fov), aspect, nearClip, farClip);
    }

    // Sync camera state from a SceneNode (position + rotation quaternion → yaw/pitch/front)
    void syncFromNode(const glm::vec3& pos, const glm::quat& rot) {
        position = pos;
        // Convert quaternion to front vector
        front    = glm::normalize(rot * glm::vec3(0, 0, -1));
        // Recover yaw and pitch from front vector
        pitch    = std::clamp(glm::degrees(glm::asin(front.y)), -89.0f, 89.0f);
        yaw      = glm::degrees(glm::atan(front.z, front.x));
        velocity = glm::vec3(0);
    }

    // Write current state back to a SceneNode.
    // Fix #7: Build quaternion from yaw and pitch directly via angle-axis
    // composition instead of glm::rotation(from, to). The shortest-arc
    // glm::rotation causes a spin when front ≈ (0,±1,0) because the
    // reference vector (0,0,-1) is nearly anti-parallel to (0,1,0) and
    // the computed rotation axis is numerically unstable.
    // Composing qYaw * qPitch is stable at all orientations.
    void syncToNode(glm::vec3& outPos, glm::quat& outRot, float& outFov) const {
        outPos = position;
        outFov = fov;
        // Yaw around world Y, then pitch around local X
        glm::quat qYaw   = glm::angleAxis(glm::radians(yaw),   glm::vec3(0, 1, 0));
        glm::quat qPitch = glm::angleAxis(glm::radians(-pitch), glm::vec3(1, 0, 0));
        outRot = glm::normalize(qYaw * qPitch);
    }

    float getYaw()   const { return yaw; }
    float getPitch() const { return pitch; }

private:
    float     yaw        = -90.0f;
    float     pitch      =   0.0f;
    float     lastX      =   0.0f;
    float     lastY      =   0.0f;
    bool      firstMouse = true;
    glm::vec3 velocity   = glm::vec3(0);

    void _updateFront() {
        glm::vec3 dir;
        dir.x = glm::cos(glm::radians(yaw)) * glm::cos(glm::radians(pitch));
        dir.y = glm::sin(glm::radians(pitch));
        dir.z = glm::sin(glm::radians(yaw)) * glm::cos(glm::radians(pitch));
        front = glm::normalize(dir);
    }
};
