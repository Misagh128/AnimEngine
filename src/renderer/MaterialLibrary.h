#pragma once
#include "Material.h"
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <iostream>

// ─── MaterialLibrary ──────────────────────────────────────────────────────────
// Fix #8 (part 2): The previous implementation used a linear vector scan for
// find() and uniqueName(). With hundreds of materials (e.g. one per submesh
// from a large imported model) this became O(n) per lookup.
// Now uses an unordered_map<name, index> for O(1) average lookup while
// keeping the ordered vector for UI iteration (panels display materials in
// creation order).

class MaterialLibrary {
public:
    // Ordered for UI iteration
    std::vector<std::shared_ptr<Material>> materials;

    MaterialLibrary() {
        auto def  = std::make_shared<Material>();
        def->name = "Default";
        _add(def);
    }

    std::shared_ptr<Material> create(const std::string& name = "") {
        auto mat  = std::make_shared<Material>();
        mat->name = name.empty() ? uniqueName("Material") : name;
        _add(mat);
        return mat;
    }

    // Returns false if mat is the default material or not found
    bool remove(const std::shared_ptr<Material>& mat) {
        if (mat == materials[0]) return false;   // protect Default
        auto it = std::find(materials.begin(), materials.end(), mat);
        if (it == materials.end()) return false;
        m_nameIndex.erase(mat->name);
        materials.erase(it);
        // Rebuild index since vector positions shifted
        _rebuildIndex();
        return true;
    }

    // O(1) average — Fix #8
    std::shared_ptr<Material> find(const std::string& name) const {
        auto it = m_nameIndex.find(name);
        if (it == m_nameIndex.end()) return nullptr;
        size_t idx = it->second;
        if (idx >= materials.size()) return nullptr;
        return materials[idx];
    }

    // O(1) average — Fix #8
    std::string uniqueName(const std::string& base) const {
        if (m_nameIndex.find(base) == m_nameIndex.end()) return base;
        int counter = 1;
        std::string candidate;
        do { candidate = base + "." + std::to_string(counter++); }
        while (m_nameIndex.find(candidate) != m_nameIndex.end());
        return candidate;
    }

    std::shared_ptr<Material> defaultMaterial() const {
        return materials[0];
    }

    // Call after renaming a material externally to keep index consistent
    void onMaterialRenamed(const std::string& oldName,
                           const std::string& newName)
    {
        auto it = m_nameIndex.find(oldName);
        if (it == m_nameIndex.end()) return;
        size_t idx = it->second;
        m_nameIndex.erase(it);
        m_nameIndex[newName] = idx;
    }

private:
    // name → index into materials vector
    std::unordered_map<std::string, size_t> m_nameIndex;

    void _add(const std::shared_ptr<Material>& mat) {
        m_nameIndex[mat->name] = materials.size();
        materials.push_back(mat);
    }

    void _rebuildIndex() {
        m_nameIndex.clear();
        for (size_t i = 0; i < materials.size(); i++)
            m_nameIndex[materials[i]->name] = i;
    }
};
