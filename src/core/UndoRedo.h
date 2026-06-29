#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <memory>
#include <functional>
#include <string>

// ─── Command ──────────────────────────────────────────────────────────────────
struct Command {
    virtual ~Command() = default;
    virtual void execute() = 0;
    virtual void undo()    = 0;
    virtual std::string description() const = 0;
};

// ─── SnapshotCommand ──────────────────────────────────────────────────────────
// Fix #3: The original SnapshotCommand<T> was used with T=SceneNode, which
// deep-copies subMeshes (GPU handles), cpuVerts (large CPU buffers), and
// ECS components on every recorded action. With MAX_HISTORY=50 this silently
// consumed hundreds of MB for scenes with imported meshes.
//
// Solution: separate lightweight snapshot types for the two common undo cases:
//   • TransformSnapshot — only stores position/rotation/scale/eulerCache.
//   • SceneSnapshot     — full scene copy; used for add/delete node.
//
// Generic SnapshotCommand<T> is kept for simple POD types (light color, etc.)
// but SceneNode is explicitly excluded — use TransformCommand or
// SceneNodeAddDeleteCommand instead.

template<typename T>
struct SnapshotCommand : Command {
    std::string m_desc;
    T           m_before, m_after;
    std::function<void(const T&)> m_apply;

    SnapshotCommand(std::string desc, T before, T after,
                    std::function<void(const T&)> apply)
        : m_desc(std::move(desc))
        , m_before(std::move(before))
        , m_after(std::move(after))
        , m_apply(std::move(apply))
    {}

    void execute() override { m_apply(m_after);  }
    void undo()    override { m_apply(m_before); }
    std::string description() const override { return m_desc; }
};

// ─── TransformSnapshot — lightweight (no mesh data) ──────────────────────────
struct TransformState {
    glm::vec3 position;
    glm::quat rotation;
    glm::vec3 scale;
    glm::vec3 eulerCache;
    bool      eulerDirty = true;
};

struct TransformCommand : Command {
    std::string   m_desc;
    TransformState m_before, m_after;
    int           m_nodeId;       // SceneManager ID, not index
    std::function<SceneNode*(int)> m_find;  // SceneManager::findById

    TransformCommand(std::string desc,
                     int nodeId,
                     TransformState before,
                     TransformState after,
                     std::function<SceneNode*(int)> find)
        : m_desc(std::move(desc))
        , m_before(std::move(before))
        , m_after(std::move(after))
        , m_nodeId(nodeId)
        , m_find(std::move(find))
    {}

    void _apply(const TransformState& s) {
        SceneNode* n = m_find(m_nodeId);
        if (!n) return;
        n->position    = s.position;
        n->rotation    = s.rotation;
        n->scale       = s.scale;
        n->m_eulerCache = s.eulerCache;
        n->m_eulerDirty = s.eulerDirty;
    }

    void execute() override { _apply(m_after);  }
    void undo()    override { _apply(m_before); }
    std::string description() const override { return m_desc; }
};

// Helper to capture transform state from a node
inline TransformState captureTransform(const SceneNode& n) {
    return { n.position, n.rotation, n.scale, n.m_eulerCache, n.m_eulerDirty };
}

// ─── UndoStack ────────────────────────────────────────────────────────────────
class UndoStack {
public:
    static constexpr int MAX_HISTORY = 50;

    // push() applies the command AND records it.
    // If you have already applied the change yourself, use record() variants
    // or pushPreApplied() which skips the execute() call.
    void push(std::unique_ptr<Command> cmd) {
        // Truncate redo history
        if (m_cursor < (int)m_history.size())
            m_history.erase(m_history.begin() + m_cursor, m_history.end());

        cmd->execute();
        m_history.push_back(std::move(cmd));

        if ((int)m_history.size() > MAX_HISTORY)
            m_history.erase(m_history.begin());

        m_cursor = (int)m_history.size();
    }

    // For commands already applied externally (e.g. UI sliders that update
    // state on every drag step) — records without calling execute() again.
    void pushPreApplied(std::unique_ptr<Command> cmd) {
        if (m_cursor < (int)m_history.size())
            m_history.erase(m_history.begin() + m_cursor, m_history.end());
        m_history.push_back(std::move(cmd));
        if ((int)m_history.size() > MAX_HISTORY)
            m_history.erase(m_history.begin());
        m_cursor = (int)m_history.size();
    }

    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor < (int)m_history.size(); }

    void undo() {
        if (!canUndo()) return;
        --m_cursor;
        m_history[m_cursor]->undo();
    }

    void redo() {
        if (!canRedo()) return;
        m_history[m_cursor]->execute();
        ++m_cursor;
    }

    // Generic snapshot record — for POD types (e.g. light color, float settings)
    template<typename T>
    void record(const std::string& desc, const T& before, const T& after,
                std::function<void(const T&)> apply)
    {
        push(std::make_unique<SnapshotCommand<T>>(desc, before, after, apply));
    }

    // Fix #3: lightweight transform record — no mesh data copied
    void recordTransform(const std::string& desc,
                         int nodeId,
                         const TransformState& before,
                         const TransformState& after,
                         std::function<SceneNode*(int)> findFn)
    {
        // Suppress no-op records (gizmo drag with no movement)
        if (before.position == after.position &&
            before.rotation == after.rotation &&
            before.scale    == after.scale)
            return;

        push(std::make_unique<TransformCommand>(desc, nodeId, before, after, findFn));
    }

    std::string lastDescription() const {
        if (m_cursor == 0) return "";
        return m_history[m_cursor - 1]->description();
    }

    void clear() {
        m_history.clear();
        m_cursor = 0;
    }

private:
    std::vector<std::unique_ptr<Command>> m_history;
    int m_cursor = 0;
};
