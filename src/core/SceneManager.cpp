#include "SceneManager.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

// ── Init ──────────────────────────────────────────────────────────────────────

void SceneManager::init(MaterialLibrary* lib) {
    m_matLib = lib;
    SceneNode cube = _makeDefaultMesh("Cube");
    _addNode(std::move(cube));
    selectedIndex = 0;
}

// ── Add helpers ───────────────────────────────────────────────────────────────

void SceneManager::addMesh(const std::string& baseName) {
    auto n  = _makeDefaultMesh(baseName);
    auto* mc = n.addComponent<MeshComponent>();
    mc->source = MeshComponent::Source::Primitive;
    selectedIndex = _addNode(std::move(n));
}

void SceneManager::addPlane(const std::string& baseName) {
    auto n  = _makeDefaultMesh(baseName);
    auto* mc = n.addComponent<MeshComponent>();
    mc->source = MeshComponent::Source::Plane;
    selectedIndex = _addNode(std::move(n));
}

void SceneManager::addPointLight(const std::string& baseName) {
    SceneNode n;
    n.name = uniqueName(baseName);
    n.type = NodeType::PointLight;
    n.addComponent<LightComponent>();
    selectedIndex = _addNode(std::move(n));
}

void SceneManager::addCamera(const std::string& baseName) {
    SceneNode n;
    n.name = uniqueName(baseName);
    n.type = NodeType::Camera;
    n.addComponent<CameraComponent>();
    selectedIndex = _addNode(std::move(n));
}

void SceneManager::addCollection(const std::string& baseName) {
    SceneNode n;
    n.name = uniqueName(baseName);
    n.type = NodeType::Collection;
    // Collections have no mesh/light/camera component — they are pure containers.
    selectedIndex = _addNode(std::move(n));
}

// ── Import ────────────────────────────────────────────────────────────────────

bool SceneManager::importModel(const std::string& path) {
    LoadedModel loaded;
    if (!ModelLoader::load(path, *m_matLib, loaded)) {
        std::cerr << "[Scene] Import failed: " << loaded.error << "\n";
        return false;
    }
    SceneNode node = ModelLoader::buildNode(loaded, *m_matLib);
    node.name      = uniqueName(loaded.sceneName);
    selectedIndex  = _addNode(std::move(node));
    std::cout << "[Scene] Imported: " << m_objects[selectedIndex].name << "\n";
    return true;
}

// ── Hierarchy ─────────────────────────────────────────────────────────────────

bool SceneManager::setParent(int childId, int parentId) {
    SceneNode* child  = findById(childId);
    SceneNode* parent = findById(parentId);
    if (!child || !parent || childId == parentId) return false;
    if (_isAncestor(childId, parentId)) return false;

    if (child->parentId != -1) {
        if (SceneNode* old = findById(child->parentId)) {
            auto& ch = old->childIds;
            ch.erase(std::remove(ch.begin(), ch.end(), childId), ch.end());
        }
    }
    child->parentId = parentId;
    parent->childIds.push_back(childId);
    return true;
}

void SceneManager::unparent(int childId) {
    SceneNode* child = findById(childId);
    if (!child || child->parentId == -1) return;
    if (SceneNode* parent = findById(child->parentId)) {
        auto& ch = parent->childIds;
        ch.erase(std::remove(ch.begin(), ch.end(), childId), ch.end());
    }
    child->parentId = -1;
}

// ── Serialization ─────────────────────────────────────────────────────────────

bool SceneManager::saveScene(const std::string& path) const {
    json root;
    root["version"] = 3;

    json arr = json::array();
    for (const auto& obj : m_objects) {
        json j;
        j["id"]       = obj.id;
        j["name"]     = obj.name;
        j["type"]     = (int)obj.type;
        j["visible"]  = obj.visible;
        j["locked"]   = obj.locked;
        j["parentId"] = obj.parentId;
        j["childIds"] = obj.childIds;

        j["pos"]    = { obj.position.x, obj.position.y, obj.position.z };
        j["rot"]    = { obj.rotation.w, obj.rotation.x,
                        obj.rotation.y, obj.rotation.z };
        j["scale"]  = { obj.scale.x, obj.scale.y, obj.scale.z };
        j["iScale"] = obj.internalScale;

        if (!obj.materialSlots.empty() && obj.materialSlots[0]) {
            const auto& mat = *obj.materialSlots[0];
            j["mat"] = {
                {"name",      mat.name},
                {"albedo",    {mat.color.r, mat.color.g, mat.color.b}},
                {"metallic",  mat.metallic},
                {"roughness", mat.roughness}
            };
        }
        if (const LightComponent* lc = obj.light()) {
            j["light"] = {
                {"color",     {lc->color.r, lc->color.g, lc->color.b}},
                {"intensity", lc->intensity},
                {"radius",    lc->radius},
                {"on",        lc->on}
            };
        }
        if (const CameraComponent* cc = obj.camera()) {
            j["cam"] = {
                {"fov",  cc->fov},
                {"near", cc->nearClip},
                {"far",  cc->farClip}
            };
        }
        if (const MeshComponent* mc = obj.mesh()) {
            j["mesh"] = {
                {"source",     (int)mc->source},
                {"importPath", mc->importPath}
            };
        }
        arr.push_back(j);
    }
    root["objects"] = arr;

    std::ofstream f(path);
    if (!f) { std::cerr << "[Scene] Cannot write: " << path << "\n"; return false; }
    f << root.dump(2);
    std::cout << "[Scene] Saved (v3): " << path << "\n";
    return true;
}

bool SceneManager::loadScene(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "[Scene] Cannot read: " << path << "\n"; return false; }

    json root;
    try { f >> root; }
    catch (const json::exception& e) {
        std::cerr << "[Scene] JSON parse error: " << e.what() << "\n";
        return false;
    }

    for (auto& o : m_objects) o.cleanup();
    m_objects.clear();
    m_idToIndex.clear();
    selectedIndex = -1;

    int version = root.value("version", 1);

    auto v3f = [](const json& j) -> glm::vec3 {
        return { j[0].get<float>(), j[1].get<float>(), j[2].get<float>() };
    };
    auto v4f = [](const json& j) -> glm::quat {
        return { j[0].get<float>(), j[1].get<float>(),
                 j[2].get<float>(), j[3].get<float>() };
    };

    int maxId = -1;
    for (const auto& j : root.value("objects", json::array())) {
        SceneNode n;
        n.id      = j.value("id",      m_nextId);
        n.name    = j.value("name",    "Object");
        n.type    = (NodeType)j.value("type",    0);
        n.visible = j.value("visible", true);
        n.locked  = j.value("locked",  false);

        if (j.contains("pos"))   n.position = v3f(j["pos"]);
        if (j.contains("rot"))   n.setRotation(v4f(j["rot"]));
        if (j.contains("scale")) n.scale    = v3f(j["scale"]);
        n.internalScale = j.value("iScale", 1.0f);

        if (version >= 3) {
            n.parentId = j.value("parentId", -1);
            if (j.contains("childIds"))
                for (auto& cid : j["childIds"])
                    n.childIds.push_back(cid.get<int>());
        }

        if (j.contains("mat") && m_matLib) {
            auto mat      = m_matLib->defaultMaterial();
            mat->name     = j["mat"].value("name", mat->name);
            if (j["mat"].contains("albedo")) mat->color = v3f(j["mat"]["albedo"]);
            mat->metallic  = j["mat"].value("metallic",  mat->metallic);
            mat->roughness = j["mat"].value("roughness", mat->roughness);
            n.materialSlots.push_back(mat);
        } else if (m_matLib && n.type == NodeType::Mesh) {
            n.materialSlots.push_back(m_matLib->defaultMaterial());
        }

        if (j.contains("light")) {
            auto* lc      = n.addComponent<LightComponent>();
            if (j["light"].contains("color")) lc->color = v3f(j["light"]["color"]);
            lc->intensity = j["light"].value("intensity", 5.0f);
            lc->radius    = j["light"].value("radius",   10.0f);
            lc->on        = j["light"].value("on",       true);
        }
        if (j.contains("cam")) {
            auto* cc    = n.addComponent<CameraComponent>();
            cc->fov      = j["cam"].value("fov",    60.0f);
            cc->nearClip = j["cam"].value("near",    0.1f);
            cc->farClip  = j["cam"].value("far",  1000.0f);
        }
        if (j.contains("mesh")) {
            auto* mc       = n.addComponent<MeshComponent>();
            mc->source     = (MeshComponent::Source)j["mesh"].value("source", 0);
            mc->importPath = j["mesh"].value("importPath", "");
        }

        maxId = std::max(maxId, n.id);
        int idx = (int)m_objects.size();
        m_objects.push_back(std::move(n));
        m_idToIndex[m_objects[idx].id] = idx;
    }

    m_nextId = maxId + 1;
    if (!m_objects.empty()) selectedIndex = 0;

    std::cout << "[Scene] Loaded (v" << version << "): " << path
              << " (" << m_objects.size() << " objects)\n";
    return true;
}

// ── Cleanup ───────────────────────────────────────────────────────────────────

void SceneManager::cleanup() {
    for (auto& o : m_objects) o.cleanup();
    m_objects.clear();
    m_idToIndex.clear();
    selectedIndex = -1;
}

// ── Helpers ───────────────────────────────────────────────────────────────────

std::string SceneManager::uniqueName(const std::string& base) const {
    bool found = false;
    for (auto& o : m_objects)
        if (o.name == base) { found = true; break; }
    if (!found) return base;

    int maxNum = 0;
    for (auto& o : m_objects) {
        if (o.name.rfind(base + ".", 0) == 0) {
            try { maxNum = std::max(maxNum,
                std::stoi(o.name.substr(base.size() + 1))); }
            catch (...) {}
        }
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "%s.%03d", base.c_str(), maxNum + 1);
    return buf;
}

int SceneManager::_addNode(SceneNode n) {
    n.id = m_nextId++;
    int idx = (int)m_objects.size();
    m_objects.push_back(std::move(n));
    m_idToIndex[m_objects[idx].id] = idx;
    return idx;
}

bool SceneManager::_isAncestor(int childId, int ancestorId) const {
    const SceneNode* n = findById(ancestorId);
    while (n && n->parentId != -1) {
        if (n->parentId == childId) return true;
        n = findById(n->parentId);
    }
    return false;
}

SceneNode SceneManager::_makeDefaultMesh(const std::string& baseName) {
    SceneNode n;
    n.type = NodeType::Mesh;
    n.name = uniqueName(baseName);
    if (m_matLib) n.materialSlots.push_back(m_matLib->defaultMaterial());
    return n;
}
