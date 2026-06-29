#pragma once
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <typeindex>
#include <algorithm>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "renderer/Material.h"
#include "renderer/Mesh.h"
#include "ecs/Component.h"
#include "ecs/Components.h"

enum class NodeType { Mesh, PointLight, Camera, Collection };

struct SceneNode {
    SceneNode() = default;

    // Deep-copy: clones ECS components and re-uploads GPU mesh from CPU data.
    // FIX D2: subMesh GPU handles are NOT shared — each copy uploads independently.
    SceneNode(const SceneNode& o)
        : type(o.type), name(o.name), visible(o.visible), locked(o.locked)
        , parentId(o.parentId), childIds(o.childIds), id(o.id)
        , position(o.position), rotation(o.rotation), scale(o.scale)
        , internalScale(o.internalScale), internalRotation(o.internalRotation)
        , materialSlots(o.materialSlots)
        , activeMaterialIndex(o.activeMaterialIndex)
        , m_eulerCache(o.m_eulerCache), m_eulerDirty(o.m_eulerDirty)
        , cpuVerts(o.cpuVerts), cpuIndices(o.cpuIndices)
    {
        // Re-upload to GPU from CPU data — never share VAO/VBO handles
        if (!cpuVerts.empty()) {
            SubMesh sm;
            sm.init(cpuVerts, cpuIndices);
            sm.materialIdx = 0;
            subMeshes.push_back(sm);
        }
        // Clone ECS components
        for (auto& [tid, comp] : o.m_components)
            if (comp) m_components[tid] = comp->clone();
    }

    SceneNode& operator=(const SceneNode& o) {
        if (this == &o) return *this;
        SceneNode tmp(o);
        *this = std::move(tmp);
        return *this;
    }
    SceneNode(SceneNode&&)            = default;
    SceneNode& operator=(SceneNode&&) = default;

    // ── Identity ──────────────────────────────────────────────────────────────
    NodeType    type    = NodeType::Mesh;
    std::string name;
    bool        visible = true;
    bool        locked  = false;

    // ── Hierarchy ─────────────────────────────────────────────────────────────
    int              parentId = -1;
    std::vector<int> childIds;
    int              id       = -1;

    // ── Transform ─────────────────────────────────────────────────────────────
    glm::vec3 position         = glm::vec3(0.0f);
    glm::quat rotation         = glm::quat(1, 0, 0, 0);
    glm::vec3 scale            = glm::vec3(1.0f);
    float     internalScale    = 1.0f;
    glm::quat internalRotation = glm::quat(1, 0, 0, 0);

    // ── GPU mesh data ─────────────────────────────────────────────────────────
    std::vector<SubMesh> subMeshes;

    // ── CPU mesh data (used for copy/paste re-upload & AABB) ─────────────────
    std::vector<float>        cpuVerts;
    std::vector<unsigned int> cpuIndices;

    // ── Materials ─────────────────────────────────────────────────────────────
    std::vector<std::shared_ptr<Material>> materialSlots;
    int activeMaterialIndex = 0;

    // ── Component API ─────────────────────────────────────────────────────────
    template<typename T, typename... Args>
    T* addComponent(Args&&... args) {
        static_assert(std::is_base_of_v<Component, T>);
        auto  c   = std::make_unique<T>(std::forward<Args>(args)...);
        T*    ptr = c.get();
        m_components[componentTypeID<T>()] = std::move(c);
        _onComponentAdded(ptr);
        return ptr;
    }

    template<typename T>
    T* getComponent() {
        auto it = m_components.find(componentTypeID<T>());
        return it == m_components.end() ? nullptr : static_cast<T*>(it->second.get());
    }
    template<typename T>
    const T* getComponent() const {
        auto it = m_components.find(componentTypeID<T>());
        return it == m_components.end() ? nullptr : static_cast<const T*>(it->second.get());
    }

    template<typename T> bool hasComponent() const { return m_components.count(componentTypeID<T>()) > 0; }
    template<typename T> void removeComponent()    { m_components.erase(componentTypeID<T>()); }

    template<typename T, typename... Args>
    T* getOrAdd(Args&&... args) {
        if (auto* c = getComponent<T>()) return c;
        return addComponent<T>(std::forward<Args>(args)...);
    }

    const std::unordered_map<ComponentTypeID, std::unique_ptr<Component>>& getComponents() const { return m_components; }
          std::unordered_map<ComponentTypeID, std::unique_ptr<Component>>& getComponents()       { return m_components; }

    LightComponent*        light()        { return getComponent<LightComponent>();  }
    const LightComponent*  light()  const { return getComponent<LightComponent>();  }
    CameraComponent*       camera()       { return getComponent<CameraComponent>(); }
    const CameraComponent* camera() const { return getComponent<CameraComponent>(); }
    MeshComponent*         mesh()         { return getComponent<MeshComponent>();   }
    const MeshComponent*   mesh()   const { return getComponent<MeshComponent>();   }

    // ── Helpers ───────────────────────────────────────────────────────────────
    bool isImported() const { auto* mc = mesh(); return mc && mc->source == MeshComponent::Source::Imported; }
    bool isPlane()    const { auto* mc = mesh(); return mc && mc->source == MeshComponent::Source::Plane;    }

    glm::mat4 buildModel() const {
        return glm::translate(glm::mat4(1), position)
             * glm::mat4_cast(rotation)
             * glm::mat4_cast(internalRotation)
             * glm::scale(glm::mat4(1), scale * internalScale);
    }

    glm::mat4 buildWorldModel(const std::vector<SceneNode>& all) const {
        const glm::mat4 local = buildModel();
        if (parentId < 0) return local;
        for (const auto& n : all)
            if (n.id == parentId) return n.buildWorldModel(all) * local;
        return local;
    }

    Material* activeMaterial() {
        if (materialSlots.empty()) return nullptr;
        return materialSlots[std::clamp(activeMaterialIndex, 0, (int)materialSlots.size()-1)].get();
    }
    const Material* activeMaterial() const {
        if (materialSlots.empty()) return nullptr;
        return materialSlots[std::clamp(activeMaterialIndex, 0, (int)materialSlots.size()-1)].get();
    }
    const Material* materialForSubMesh(int i) const {
        if (i < 0 || i >= (int)subMeshes.size()) return activeMaterial();
        const int mi = subMeshes[i].materialIdx;
        if (mi < 0 || mi >= (int)materialSlots.size()) return activeMaterial();
        return materialSlots[mi].get();
    }

    // ── Euler angle cache ─────────────────────────────────────────────────────
    mutable glm::vec3 m_eulerCache = glm::vec3(0);
    mutable bool      m_eulerDirty = true;

    glm::vec3 getEuler() const {
        if (m_eulerDirty) { m_eulerCache = glm::degrees(glm::eulerAngles(rotation)); m_eulerDirty = false; }
        return m_eulerCache;
    }
    void setEuler(const glm::vec3& e)    { m_eulerCache = e; m_eulerDirty = false; rotation = glm::quat(glm::radians(e)); }
    void setRotation(const glm::quat& q) { rotation = q; m_eulerDirty = true; }

    void cleanup() {
        for (auto& sub : subMeshes) sub.cleanup();
        subMeshes.clear();
        cpuVerts.clear();
        cpuIndices.clear();
        m_components.clear();
    }

private:
    std::unordered_map<ComponentTypeID, std::unique_ptr<Component>> m_components;

    template<typename T>
    void _onComponentAdded(T* comp) {
        if constexpr (std::is_same_v<T, LightComponent>)       type = NodeType::PointLight;
        else if constexpr (std::is_same_v<T, CameraComponent>) type = NodeType::Camera;
    }
};
