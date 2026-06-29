#pragma once
#include "Component.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <functional>

// ── MeshComponent ─────────────────────────────────────────────────────────────
// Source of truth for mesh type. Renderer reads this directly.
struct MeshComponent : Component {
    enum class Source { Primitive, Plane, Imported } source = Source::Primitive;
    std::string importPath;
    COMPONENT_CLONE(MeshComponent)
    std::string typeName() const override { return "Mesh"; }
};

// ── LightComponent ────────────────────────────────────────────────────────────
// Source of truth for point light data. Renderer reads this directly.
// No legacy mirror fields — SceneNode::light() is the only access path.
struct LightComponent : Component {
    glm::vec3 color     = glm::vec3(1.0f);
    float     intensity = 5.0f;
    float     radius    = 10.0f;
    bool      on        = true;   // replaces legacy lightEnabled
    COMPONENT_CLONE(LightComponent)
    std::string typeName() const override { return "PointLight"; }
};

// ── CameraComponent ───────────────────────────────────────────────────────────
// Source of truth for camera data. Replaces legacy cameraFov field.
struct CameraComponent : Component {
    float fov     = 60.0f;   // degrees
    float nearClip = 0.1f;
    float farClip  = 1000.0f;
    COMPONENT_CLONE(CameraComponent)
    std::string typeName() const override { return "Camera"; }
};

// ── TagComponent ──────────────────────────────────────────────────────────────
struct TagComponent : Component {
    std::string tag;
    COMPONENT_CLONE(TagComponent)
    std::string typeName() const override { return "Tag"; }
    TagComponent() = default;
    explicit TagComponent(const std::string& t) : tag(t) {}
};

// ── ScriptComponent ───────────────────────────────────────────────────────────
struct ScriptComponent : Component {
    std::string scriptName;
    std::function<void(float dt)> onUpdate;
    std::unique_ptr<Component> clone() const override {
        auto c = std::make_unique<ScriptComponent>();
        c->scriptName = scriptName;
        c->enabled    = enabled;
        // onUpdate intentionally not cloned
        return c;
    }
    std::string typeName() const override { return "Script"; }
};

// ── VisibilityComponent ───────────────────────────────────────────────────────
struct VisibilityComponent : Component {
    bool castShadow    = true;
    bool receiveShadow = true;
    COMPONENT_CLONE(VisibilityComponent)
    std::string typeName() const override { return "Visibility"; }
};

// ── RigidBodyComponent ────────────────────────────────────────────────────────
struct RigidBodyComponent : Component {
    float mass        = 1.0f;
    bool  isKinematic = false;
    bool  useGravity  = true;
    COMPONENT_CLONE(RigidBodyComponent)
    std::string typeName() const override { return "RigidBody"; }
};
