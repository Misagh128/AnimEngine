#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <functional>
#include <vector>
#include "../core/SceneManager.h"
#include "../scene/SceneNode.h"

// forward declarations
class  Camera;
class  SceneRenderer;
class  MaterialLibrary;
class  Framebuffer;
struct LightingData;

// ─── ViewportInfo ─────────────────────────────────────────────────────────────
struct ViewportInfo {
    float x = 0, y = 0;
    float w = 800, h = 600;
    float aspect() const { return w > 0 ? w / h : 1.0f; }
};

// ─── ViewportShadingMode ──────────────────────────────────────────────────────
// Controls what the viewport renders.
//   Wireframe      — all geometry as wireframe, no shading
//   MaterialPreview — albedo/texture only, no lighting/shadow/SSAO
//   Rendered       — full PBR pipeline (default)
enum class ViewportShadingMode { Wireframe, MaterialPreview, Rendered };

// ─── EngineContext ────────────────────────────────────────────────────────────
// Shared read/write access point for all plugins and subsystems.
// All pointers must remain valid for the lifetime of the engine.

struct EngineContext {
    // ── core ──────────────────────────────────────────────────────────────────
    GLFWwindow*      window      = nullptr;
    SceneManager*    scene       = nullptr;   // Single Source of Truth
    SceneRenderer*   renderer    = nullptr;
    Camera*          camera      = nullptr;
    MaterialLibrary* matLib      = nullptr;
    Framebuffer*     framebuffer = nullptr;
    LightingData*    lighting    = nullptr;
    ViewportInfo*    viewport    = nullptr;

    // ── frame state ───────────────────────────────────────────────────────────
    float               deltaTime   = 0.0f;
    float               totalTime   = 0.0f;
    bool                camActive   = false;
    ViewportShadingMode shadingMode = ViewportShadingMode::Rendered;

    // ── primitive helpers ─────────────────────────────────────────────────────
    std::function<std::vector<float>()> getCubeVerts;
    std::function<std::vector<float>()> getPlaneVerts;
    std::function<void()>               drawCubeMesh;
    std::function<void()>               drawPlaneMesh;

    // ── convenience ───────────────────────────────────────────────────────────
    SceneNode* selectedNode() const { return scene ? scene->selected() : nullptr; }

    bool isValid() const {
        return window && scene && renderer && camera
            && matLib && framebuffer && lighting && viewport;
    }

    bool viewportCursorPos(double& outX, double& outY) const {
        if (!window || !viewport) return false;
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        outX = mx - viewport->x;
        outY = my - viewport->y;
        return (mx >= viewport->x && mx <= viewport->x + viewport->w &&
                my >= viewport->y && my <= viewport->y + viewport->h);
    }

    bool isCursorInViewport() const {
        double x, y;
        return viewportCursorPos(x, y);
    }
};
