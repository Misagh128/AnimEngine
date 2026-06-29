#pragma once
#include <vector>
#include <string>
#include <functional>
#include <algorithm>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include "../scene/SceneNode.h"
#include "../renderer/MaterialLibrary.h"
#include "../renderer/ModelLoader.h"

using json = nlohmann::json;

// Max point lights supported by the PBR shader.
inline constexpr int MAX_POINT_LIGHTS = 4;

// ─── Shared AABB helper ───────────────────────────────────────────────────────
// FIX (A5): The previous approximation ignored rotation and parent transforms.
// The corrected version transforms each mesh's local AABB corners by the full
// world matrix, so rotated/parented objects fit the shadow frustum correctly.
inline void computeSceneAABB(const std::vector<SceneNode>& objects,
                              glm::vec3& outMin, glm::vec3& outMax)
{
    outMin = glm::vec3( 1e30f);
    outMax = glm::vec3(-1e30f);

    // Local-space half-extents for primitives (cube ±0.5, plane ±0.5 in XZ)
    constexpr glm::vec3 kCubeHalf(0.5f, 0.5f, 0.5f);
    constexpr glm::vec3 kPlaneHalf(0.5f, 0.01f, 0.5f);

    for (const auto& obj : objects) {
        if (!obj.visible || obj.type != NodeType::Mesh) continue;

        const glm::mat4 world = obj.buildWorldModel(objects);

        // Pick local AABB extents
        glm::vec3 localMin, localMax;
        if (!obj.cpuVerts.empty()) {
            // Use actual vertex data for imported meshes
            localMin = glm::vec3( 1e30f);
            localMax = glm::vec3(-1e30f);
            for (int i = 0; i + 2 < (int)obj.cpuVerts.size(); i += 11) {
                const glm::vec3 p(obj.cpuVerts[i], obj.cpuVerts[i+1], obj.cpuVerts[i+2]);
                localMin = glm::min(localMin, p);
                localMax = glm::max(localMax, p);
            }
        } else {
            const glm::vec3 half = obj.isPlane() ? kPlaneHalf : kCubeHalf;
            localMin = -half;
            localMax =  half;
        }

        // Transform all 8 AABB corners to world space
        for (int cx = 0; cx < 2; cx++)
        for (int cy = 0; cy < 2; cy++)
        for (int cz = 0; cz < 2; cz++) {
            const glm::vec3 corner(
                cx ? localMax.x : localMin.x,
                cy ? localMax.y : localMin.y,
                cz ? localMax.z : localMin.z);
            const glm::vec3 w = glm::vec3(world * glm::vec4(corner, 1.0f));
            outMin = glm::min(outMin, w);
            outMax = glm::max(outMax, w);
        }
    }

    // Fallback if scene is empty
    if (outMin.x > outMax.x) {
        outMin = glm::vec3(-10.0f);
        outMax = glm::vec3( 10.0f);
    }
}

// ─── SceneManager ─────────────────────────────────────────────────────────────
// Single Source of Truth for scene data.
// m_objects is private — all mutations go through the public API so
// m_idToIndex stays consistent.

class SceneManager {
public:
    int                                     selectedIndex = -1;
    std::function<void(const std::string&)> onImportFBX;

    const std::vector<SceneNode>& objects()   const { return m_objects; }
    std::vector<SceneNode>&       objectsRw()       { return m_objects; }

    SceneNode* selected() {
        if (selectedIndex < 0 || selectedIndex >= (int)m_objects.size()) return nullptr;
        return &m_objects[selectedIndex];
    }
    const SceneNode* selected() const {
        if (selectedIndex < 0 || selectedIndex >= (int)m_objects.size()) return nullptr;
        return &m_objects[selectedIndex];
    }

    SceneNode* findById(int id) {
        auto it = m_idToIndex.find(id);
        return it == m_idToIndex.end() ? nullptr : &m_objects[it->second];
    }
    const SceneNode* findById(int id) const {
        auto it = m_idToIndex.find(id);
        return it == m_idToIndex.end() ? nullptr : &m_objects[it->second];
    }

    void deleteSelected() { deleteAt(selectedIndex); }

    void deleteAt(int index) {
        if (index < 0 || index >= (int)m_objects.size()) return;
        const int removedId = m_objects[index].id;
        m_objects[index].cleanup();
        m_objects.erase(m_objects.begin() + index);
        m_idToIndex.erase(removedId);
        _rebuildIndex();
        selectedIndex = m_objects.empty() ? -1
                      : std::min(index, (int)m_objects.size() - 1);
    }

    int size() const { return (int)m_objects.size(); }

    // ── declared in SceneManager.cpp ─────────────────────────────────────────
    void init(MaterialLibrary* lib);
    void addMesh      (const std::string& baseName = "Cube");
    void addPlane     (const std::string& baseName = "Plane");
    void addPointLight(const std::string& baseName = "PointLight");
    void addCamera    (const std::string& baseName = "Camera");
    void addCollection(const std::string& baseName = "Collection");
    int  addNodeRaw(SceneNode&& node) { return _addNode(std::move(node)); }

    bool importModel(const std::string& path);
    bool setParent(int childId, int parentId);
    void unparent (int childId);
    bool saveScene(const std::string& path) const;
    bool loadScene(const std::string& path);
    void cleanup();
    std::string uniqueName(const std::string& base) const;

    void computeSceneBounds(glm::vec3& outMin, glm::vec3& outMax) const {
        computeSceneAABB(m_objects, outMin, outMax);
    }

private:
    std::vector<SceneNode>       m_objects;
    MaterialLibrary*             m_matLib  = nullptr;
    int                          m_nextId  = 0;
    std::unordered_map<int, int> m_idToIndex;

    void _rebuildIndex() {
        m_idToIndex.clear();
        for (int i = 0; i < (int)m_objects.size(); i++)
            m_idToIndex[m_objects[i].id] = i;
    }

    int  _addNode(SceneNode n);
    bool _isAncestor(int childId, int ancestorId) const;
    SceneNode _makeDefaultMesh(const std::string& baseName);
};
