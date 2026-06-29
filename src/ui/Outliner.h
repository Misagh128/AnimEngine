#pragma once
#include "../../external/icons/IconsFontAwesome6.h"
#include "ecs/Components.h"
#include "ui/UIHelpers.h"
#include <imgui.h>
#include <nfd.h>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cctype>
#include "scene/SceneNode.h"
#include "../core/SceneManager.h"

// ─── Outliner ────────────────────────────────────────────────────────────────

class Outliner {
public:
    explicit Outliner(SceneManager& scene) : m_scene(scene) {}

    std::vector<SceneNode>& objects()             { return m_scene.objectsRw(); }
    const std::vector<SceneNode>& objects() const { return m_scene.objects(); }
    int& selectedIndex()                          { return m_scene.selectedIndex; }
    int  selectedIndex() const                    { return m_scene.selectedIndex; }

    std::function<void(const std::string&)> onImportFBX;

    void draw() {
        ImGui::Begin("Outliner");

        // ─── Search Bar ──────────────────────────────────────────────────────
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##search", "  Search...",
                                 m_searchBuf, sizeof(m_searchBuf));
        ImGui::Separator();

        if (ImGui::Button("+ Add"))    ImGui::OpenPopup("add_popup");
        ImGui::SameLine();
        if (ImGui::Button("Import"))   ImGui::OpenPopup("import_popup");

        if (ImGui::BeginPopup("add_popup")) {
            if (ImGui::MenuItem("Cube"))        m_scene.addMesh("Cube");
            if (ImGui::MenuItem("Plane"))       m_scene.addPlane("Plane");
            if (ImGui::MenuItem("Point Light")) m_scene.addPointLight("PointLight");
            if (ImGui::MenuItem("Camera"))      m_scene.addCamera("Camera");
            ImGui::Separator();
            if (ImGui::MenuItem(ICON_FA_FOLDER_OPEN "  Collection"))
                m_scene.addCollection("Collection");
            ImGui::EndPopup();
        }
        if (ImGui::BeginPopup("import_popup")) {
            ImGui::SeparatorText("Import Model");
            if (ImGui::MenuItem("FBX  (.fbx)"))        _openImportDialog("fbx");
            if (ImGui::MenuItem("OBJ  (.obj)"))         _openImportDialog("obj");
            if (ImGui::MenuItem("GLTF (.gltf, .glb)")) _openImportDialog("gltf,glb");
            ImGui::EndPopup();
        }

        ImGui::Separator();

        // ─── Tree ─────────────────────────────────────────────────────────────
        std::string filter = _toLower(m_searchBuf);
        m_deleteId = -1;   // reset pending delete

        for (auto& obj : m_scene.objectsRw()) {
            if (obj.parentId == -1)
                _drawNode(obj, filter, 0);
        }

        if (m_deleteId != -1) {
            int idx = _indexById(m_deleteId);
            if (idx >= 0) m_scene.deleteAt(idx);
            m_deleteId = -1;
        }
        if (m_deleteHierarchyId != -1) {
            _deleteHierarchy(m_deleteHierarchyId);
            m_deleteHierarchyId = -1;
        }
        // ── Keyboard shortcuts ────────────────────────────────────────────────
        if (ImGui::IsWindowFocused()) {
            bool ctrl = ImGui::GetIO().KeyCtrl;
            if (ImGui::IsKeyPressed(ImGuiKey_Delete) && !ctrl && m_scene.selectedIndex >= 0) {
                m_deleteId = (m_scene.selectedIndex < (int)m_scene.objectsRw().size())
                    ? m_scene.objectsRw()[m_scene.selectedIndex].id : -1;
            }
            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C) && m_scene.selectedIndex >= 0
                && m_scene.selectedIndex < (int)m_scene.objectsRw().size()) {
                m_clipboard = m_scene.objectsRw()[m_scene.selectedIndex];
                m_hasClipboard = true;
            }
            if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V) && m_hasClipboard) {
                _pasteClipboard(-1);
            }
        }

        ImVec2 remainingSize(ImGui::GetContentRegionAvail().x,
                             std::max(ImGui::GetContentRegionAvail().y, 20.0f));
        ImGui::InvisibleButton("##unparent_zone", remainingSize);
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* p =
                    ImGui::AcceptDragDropPayload("OUTLINER_NODE")) {
                int draggedId = *(const int*)p->Data;
                m_scene.unparent(draggedId);
            }
            ImGui::EndDragDropTarget();
        }

        ImGui::End();
    }

private:
    SceneManager& m_scene;
    char          m_searchBuf[128] = "";
    int           m_deleteId          = -1;
    int           m_deleteHierarchyId = -1;
    SceneNode     m_clipboard;
    bool          m_hasClipboard      = false;

    void _drawNode(SceneNode& obj, const std::string& filter, int depth) {
        bool hasChildren = !obj.childIds.empty();

        if (!filter.empty() && !_nodeMatchesFilter(obj, filter))
            return;

        ImGui::PushID(obj.id);

        // ─── TreeNode flags ───────────────────────────────────────────────────
        ImGuiTreeNodeFlags flags =
            ImGuiTreeNodeFlags_OpenOnArrow      |
            ImGuiTreeNodeFlags_OpenOnDoubleClick|
            ImGuiTreeNodeFlags_SpanAvailWidth   |
            ImGuiTreeNodeFlags_FramePadding;

        if (!hasChildren)
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

        int selIdx = _indexById(obj.id);
        if (selIdx >= 0 && m_scene.selectedIndex == selIdx)
            flags |= ImGuiTreeNodeFlags_Selected;

        ImVec4 iconColor;
        const char* iconStr;
        if (obj.type == NodeType::PointLight) {
            iconStr   = ICON_FA_LIGHTBULB;
            iconColor = ImVec4(0.737f, 0.502f, 0.306f, 1.0f);
        } else if (obj.type == NodeType::Camera) {
            iconStr   = ICON_FA_CAMERA;
            iconColor = ImVec4(0.737f, 0.502f, 0.306f, 1.0f);
        } else if (obj.type == NodeType::Collection) {
            iconStr   = ICON_FA_FOLDER_OPEN;
            iconColor = ImVec4(0.737f, 0.502f, 0.306f, 1.0f);
        } else {
            iconStr   = ICON_FA_CUBE;
            iconColor = ImVec4(0.737f, 0.502f, 0.306f, 1.0f);
        }

        // Build label: icon colored #BC804E, name white
        // We pass the full label to TreeNodeEx so arrow/selection work correctly,
        // but render with white text and draw the icon on top via SameLine overlay.
        std::string nodeId = "##node" + std::to_string(obj.id);
        std::string label  = std::string(iconStr) + "  " + obj.name;

        float cursorX = ImGui::GetCursorPosX();
        ImGui::SetCursorPosX(cursorX + depth * 12.0f);

        // TreeNode with icon (#BC804E) + name (white) rendered inline.
        // We push icon color, draw the full label, then manually re-color the name
        // portion using a PushStyleColor swap trick — but the cleanest reliable way
        // in Dear ImGui is to render a hidden-label TreeNode for expand/select
        // interaction, then SameLine the two colored text pieces.
        //
        // flags already set SpanAvailWidth so the hit area covers the full row.
        ImGui::PushStyleColor(ImGuiCol_Text, iconColor);   // icon color for indent arrow
        bool open = ImGui::TreeNodeEx(nodeId.c_str(), flags, "");  // empty label
        ImGui::PopStyleColor();
        ImGui::SameLine(0, 0);
        // Icon glyph in #BC804E
        ImGui::PushStyleColor(ImGuiCol_Text, iconColor);
        ImGui::TextUnformatted(iconStr);
        ImGui::PopStyleColor();
        ImGui::SameLine(0, 6);
        // Name in white
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::TextUnformatted(obj.name.c_str());
        ImGui::PopStyleColor();

        // ─── selection + right-click registration ────────────────────────────
        // IMPORTANT: capture right-click on the TreeNode item HERE, before any
        // SameLine buttons steal "last item" focus from ImGui's popup system.
        std::string ctxId = "obj_ctx_" + std::to_string(obj.id);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen())
            if (selIdx >= 0) m_scene.selectedIndex = selIdx;
        // Register right-click on this exact item so the popup ID is bound to it
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            if (selIdx >= 0) m_scene.selectedIndex = selIdx;
            ImGui::OpenPopup(ctxId.c_str());
        }

        // ─── drag source ──────────────────────────────────────────────────────
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            ImGui::SetDragDropPayload("OUTLINER_NODE", &obj.id, sizeof(int));
            ImGui::TextColored(iconColor, "%s", iconStr);
            ImGui::SameLine(0, 4);
            ImGui::TextUnformatted(obj.name.c_str());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* p =
                    ImGui::AcceptDragDropPayload("OUTLINER_NODE")) {
                int draggedId = *(const int*)p->Data;
                if (draggedId != obj.id)
                    m_scene.setParent(draggedId, obj.id);
            }
            ImGui::EndDragDropTarget();
        }

        float rightEdge = ImGui::GetContentRegionMax().x;

        ImGui::SameLine(rightEdge - 50.0f);
        _iconButton("##eye",
            obj.visible ? " O " : " - ",
            obj.visible ? ImVec4(0.8f,0.8f,0.8f,1) : ImVec4(0.4f,0.4f,0.4f,1),
            [&]{ obj.visible = !obj.visible; });

        ImGui::SameLine(rightEdge - 26.0f);
        _iconButton("##lock",
            obj.locked ? " # " : " = ",
            obj.locked ? ImVec4(0.85f,0.45f,0.35f,1) : ImVec4(0.5f,0.5f,0.5f,1),
            [&]{ obj.locked = !obj.locked; });

        // ─── Context Menu ─────────────────────────────────────────────────────
        // Use BeginPopup (not BeginPopupContextItem) because we manually called
        // OpenPopup above right when IsItemClicked(Right) fired on the TreeNode.
        if (ImGui::BeginPopup(ctxId.c_str())) {
            // Header: object name (non-editable title)
            ImGui::TextColored(iconColor, "%s", iconStr); ImGui::SameLine(0,4); ImGui::Text("%s", obj.name.c_str());
            ImGui::Separator();

            // ── Copy / Paste ───────────────────────────────────────────────────
            if (ImGui::MenuItem("Copy", "Ctrl+C")) {
                m_clipboard = obj;
                m_hasClipboard = true;
            }
            if (ImGui::MenuItem("Paste", "Ctrl+V", false, m_hasClipboard)) {
                _pasteClipboard(obj.id);
            }
            ImGui::Separator();

            // ── Delete ─────────────────────────────────────────────────────────
            if (ImGui::MenuItem("Delete", "Delete"))
                m_deleteId = obj.id;
            if (ImGui::MenuItem("Delete Hierarchy"))
                m_deleteHierarchyId = obj.id;
            ImGui::Separator();

            // ── Select ─────────────────────────────────────────────────────────
            if (ImGui::MenuItem("Select")) {
                int idx = _indexById(obj.id);
                if (idx >= 0) m_scene.selectedIndex = idx;
            }
            if (ImGui::MenuItem("Select Hierarchy")) {
                _selectHierarchy(obj);
            }
            if (ImGui::MenuItem("Deselect"))
                m_scene.selectedIndex = -1;
            ImGui::Separator();

            // ── Collection ─────────────────────────────────────────────────────
            if (ImGui::MenuItem("New Collection")) {
                m_scene.addCollection("Collection");
                // Auto-parent the right-clicked object into the new collection
                int colIdx = m_scene.selectedIndex;
                if (colIdx >= 0 && colIdx < (int)m_scene.objectsRw().size()) {
                    int colId = m_scene.objectsRw()[colIdx].id;
                    if (colId != obj.id)
                        m_scene.setParent(obj.id, colId);
                }
            }

            ImGui::EndPopup();
        }

        if (open && hasChildren) {
            for (int childId : obj.childIds) {
                SceneNode* child = m_scene.findById(childId);
                if (child) _drawNode(*child, filter, depth + 1);
            }
            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    // ─── helpers ─────────────────────────────────────────────────────────────
    void _iconButton(const char* id, const char* icon, ImVec4 color,
                     std::function<void()> onClick) {
        ImGui::PushStyleColor(ImGuiCol_Text,          color);
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1,1,1,0.08f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(1,1,1,0.15f));

        if (ImGui::SmallButton(id)) onClick();
        ImGui::PopStyleColor(4);
    }

    bool _nodeMatchesFilter(const SceneNode& obj, const std::string& filter) const {
        if (_toLower(obj.name).find(filter) != std::string::npos) return true;
        for (int childId : obj.childIds) {
            const SceneNode* child = m_scene.findById(childId);
            if (child && _nodeMatchesFilter(*child, filter)) return true;
        }
        return false;
    }

    int _indexById(int id) const {
        for (int i = 0; i < (int)m_scene.objectsRw().size(); i++)
            if (m_scene.objectsRw()[i].id == id) return i;
        return -1;
    }

    std::string _toLower(const std::string& s) const {
        std::string out = s;
        std::transform(out.begin(), out.end(), out.begin(),
            [](unsigned char c){ return std::tolower(c); });
        return out;
    }


    // ─── clipboard ────────────────────────────────────────────────────────────
    void _pasteClipboard(int parentId) {
        // Clone the clipboard node with a new unique name and new ID
        SceneNode fresh = m_clipboard;
        fresh.name      = m_scene.uniqueName(fresh.name);
        fresh.parentId  = -1;
        fresh.childIds.clear();
        // Clear out component references that refer to old IDs
        int newIdx = m_scene.addNodeRaw(std::move(fresh));
        if (parentId >= 0 && newIdx >= 0 && newIdx < (int)m_scene.objectsRw().size())
            m_scene.setParent(m_scene.objectsRw()[newIdx].id, parentId);
        if (newIdx >= 0) m_scene.selectedIndex = newIdx;
    }

    // ─── hierarchy delete ────────────────────────────────────────────────────
    void _deleteHierarchy(int nodeId) {
        SceneNode* n = m_scene.findById(nodeId);
        if (!n) return;
        // Delete children first (copy vector — deletion invalidates)
        std::vector<int> children = n->childIds;
        for (int cid : children) _deleteHierarchy(cid);
        // Now delete self
        int idx = _indexById(nodeId);
        if (idx >= 0) m_scene.deleteAt(idx);
    }

    // ─── hierarchy select ────────────────────────────────────────────────────
    void _selectHierarchy(SceneNode& root) {
        // Select root
        int idx = _indexById(root.id);
        if (idx >= 0) m_scene.selectedIndex = idx;
        // Note: engine currently supports single selection; multi-select
        // would require a selectedIds set. For now selects the deepest child.
        for (int cid : root.childIds) {
            SceneNode* child = m_scene.findById(cid);
            if (child) _selectHierarchy(*child);
        }
    }

    void _openImportDialog(const std::string& ext) {
        nfdfilteritem_t filters[] = { { "3D Models", ext.c_str() } };
        nfdchar_t* outPath = nullptr;
        if (NFD_OpenDialog(&outPath, filters, 1, nullptr) == NFD_OKAY && outPath) {
            if (onImportFBX) onImportFBX(std::string(outPath));
            NFD_FreePath(outPath);
        }
    }
};
