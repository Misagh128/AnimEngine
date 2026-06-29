#pragma once
#include <string>
#include <glm/glm.hpp>
#include "EngineContext.h"

// ─── PluginCapability ─────────────────────────────────────────────────────────

enum class PluginCapability : uint32_t {
    None        = 0,
    SceneRead   = 1 << 0,
    SceneWrite  = 1 << 1,
    Render      = 1 << 2,
    UI          = 1 << 3,
    Input       = 1 << 4,
    Camera      = 1 << 5,
    All         = 0xFFFFFFFF
};

inline PluginCapability operator|(PluginCapability a, PluginCapability b) {
    return static_cast<PluginCapability>(
        static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}
inline bool hasCapability(PluginCapability set, PluginCapability flag) {
    return (static_cast<uint32_t>(set) & static_cast<uint32_t>(flag)) != 0;
}

// ─── Input events ─────────────────────────────────────────────────────────────

struct KeyEvent {
    int key;
    int action;   // GLFW_PRESS / GLFW_RELEASE / GLFW_REPEAT
    int mods;
};

struct MouseButtonEvent {
    int    button;
    int    action;
    int    mods;
    double x, y;
};

struct ScrollEvent {
    double xOffset;
    double yOffset;
};

// ─── IPlugin ─────────────────────────────────────────────────────────────────
// Plugin lifecycle:
//   onInit → [onUpdate / onKeyEvent / onRenderScene / onRenderUI] → onShutdown
//
// Dynamic plugin ABI (extern "C"):
//   IPlugin* createPlugin();
//   void     destroyPlugin(IPlugin*);

class IPlugin {
public:
    virtual ~IPlugin() = default;

    // ── metadata ──────────────────────────────────────────────────────────────
    virtual std::string name()        const = 0;
    virtual std::string version()     const = 0;
    virtual std::string description() const = 0;
    virtual std::string author()      const { return ""; }

    virtual PluginCapability capabilities() const { return PluginCapability::None; }

    // ── lifecycle ─────────────────────────────────────────────────────────────
    virtual void onInit    (EngineContext& ctx) {}
    virtual void onUpdate  (EngineContext& ctx) {}
    virtual void onShutdown(EngineContext& ctx) {}

    // ── input ─────────────────────────────────────────────────────────────────
    virtual bool onKeyEvent   (EngineContext& ctx, const KeyEvent&         e) { return false; }
    virtual bool onMouseButton(EngineContext& ctx, const MouseButtonEvent& e) { return false; }
    virtual bool onScroll     (EngineContext& ctx, const ScrollEvent&      e) { return false; }

    // ── render ────────────────────────────────────────────────────────────────
    virtual void onRenderScene(EngineContext& ctx, const glm::mat4& view, const glm::mat4& proj) {}
    virtual void onRenderUI   (EngineContext& ctx) {}

    // ── state ─────────────────────────────────────────────────────────────────
    bool enabled = true;
};

using CreatePluginFn  = IPlugin*(*)();
using DestroyPluginFn = void(*)(IPlugin*);
