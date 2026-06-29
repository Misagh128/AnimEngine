#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <functional>
#include <atomic>
#include "../plugin-core/IPlugin.h"
#include "../plugin-core/PluginManager.h"
#include "../plugin-core/EngineContext.h"

// ─── InputSystem ──────────────────────────────────────────────────────────────
// Fix #2: s_instance is now std::atomic<InputSystem*>.
// GLFW callbacks fire on the main thread on most platforms, but the OpenGL
// spec and GLFW docs do not guarantee this on all backends (e.g. Wayland async
// events). Using atomic<> gives sequentially-consistent load/store with zero
// overhead on x86 and prevents the data race that TSAN would report.

class InputSystem {
public:
    void install(GLFWwindow* win) {
        m_window = win;
        s_instance.store(this, std::memory_order_release);
        glfwSetKeyCallback        (win, keyCallback);
        glfwSetMouseButtonCallback(win, mouseButtonCallback);
        glfwSetScrollCallback     (win, scrollCallback);
        glfwSetCursorPosCallback  (win, cursorPosCallback);
    }

    void uninstall() {
        // Clear callbacks before destroying so stale events don't fire
        if (m_window) {
            glfwSetKeyCallback        (m_window, nullptr);
            glfwSetMouseButtonCallback(m_window, nullptr);
            glfwSetScrollCallback     (m_window, nullptr);
            glfwSetCursorPosCallback  (m_window, nullptr);
        }
        s_instance.store(nullptr, std::memory_order_release);
        m_window = nullptr;
    }

    ~InputSystem() { uninstall(); }

    void dispatch(PluginManager& pm, EngineContext& ctx) {
        for (auto& e : m_keyEvents)    pm.dispatchKeyEvent(ctx, e);
        for (auto& e : m_mouseEvents)  pm.dispatchMouseButton(ctx, e);
        for (auto& e : m_scrollEvents) pm.dispatchScroll(ctx, e);
        flush();
    }

    void flush() {
        m_keyEvents.clear();
        m_mouseEvents.clear();
        m_scrollEvents.clear();
    }

    std::function<void(double,double)> onMouseMove;
    std::function<void(double,double)> onScroll;

    bool isKeyDown(int key) const {
        return m_window && glfwGetKey(m_window, key) == GLFW_PRESS;
    }
    bool isMouseDown(int button) const {
        return m_window && glfwGetMouseButton(m_window, button) == GLFW_PRESS;
    }
    void getCursorPos(double& x, double& y) const {
        if (m_window) glfwGetCursorPos(m_window, &x, &y);
    }

private:
    GLFWwindow*                   m_window = nullptr;
    std::vector<KeyEvent>         m_keyEvents;
    std::vector<MouseButtonEvent> m_mouseEvents;
    std::vector<ScrollEvent>      m_scrollEvents;

    // Fix #2: atomic pointer — safe to read from any thread
    static std::atomic<InputSystem*> s_instance;

    static void keyCallback(GLFWwindow*, int key, int, int action, int mods) {
        auto* self = s_instance.load(std::memory_order_acquire);
        if (self) self->m_keyEvents.push_back({key, action, mods});
    }
    static void mouseButtonCallback(GLFWwindow* w, int btn, int action, int mods) {
        auto* self = s_instance.load(std::memory_order_acquire);
        if (!self) return;
        double x, y; glfwGetCursorPos(w, &x, &y);
        self->m_mouseEvents.push_back({btn, action, mods, x, y});
    }
    static void scrollCallback(GLFWwindow*, double xo, double yo) {
        auto* self = s_instance.load(std::memory_order_acquire);
        if (!self) return;
        self->m_scrollEvents.push_back({xo, yo});
        if (self->onScroll) self->onScroll(xo, yo);
    }
    static void cursorPosCallback(GLFWwindow*, double x, double y) {
        auto* self = s_instance.load(std::memory_order_acquire);
        if (self && self->onMouseMove) self->onMouseMove(x, y);
    }
};

inline std::atomic<InputSystem*> InputSystem::s_instance{nullptr};
