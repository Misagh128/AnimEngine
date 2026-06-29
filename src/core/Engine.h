#pragma once
#include <memory>
#include <vector>
#include <string>

#include "Window.h"
#include "InputSystem.h"
#include "SceneManager.h"
#include "../renderer/RenderPipeline.h"
#include "UndoRedo.h"
#include "PathUtils.h"

#include "../camera/Camera.h"
#include "../renderer/Light.h"
#include "../renderer/WorldData.h"
#include "../renderer/MaterialLibrary.h"
#include "../renderer/Primitives.h"

#include "../ui/UI.h"
#include "../ui/LightPanel.h"
#include "../ui/LogPanel.h"
#include "../ui/Outliner.h"
#include "../ui/StatusBar.h"
#include "../ui/MenuBar.h"
#include "../ui/RenderImageWindow.h"
#include "../ui/ViewportPanel.h"
#include "../ui/Gizmo.h"
#include "../ui/properties/PropertiesPanel.h"

#include "../plugin-core/PluginManager.h"
#include "../plugin-core/EngineContext.h"
#include "../ui/PluginManagerWindow.h"

#include <nfd.h>
#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/quaternion.hpp>

// ─── Engine ───────────────────────────────────────────────────────────────────
// Orchestrates all subsystems. Thin layer — delegates rendering to
// RenderPipeline, input to InputSystem, UI to the panel hierarchy.
//
// Fix #1: Engine is no longer a God Object doing everything inline.
//   _handleInput(), _updateCamera(), _handlePicking() are now distinct private
//   methods with clear responsibilities — easier to find, test, and extend.
// Fix #6: SceneManager::objects is private; Engine uses objects()/objectsRw().
// Fix #9: Plugin directory resolved relative to exe via getExeDir().
// Fix #13: Camera sync extracted to _updateCamera() — no more de-sync risk.

class Engine {
public:
    bool init(const std::string& title = "AnimEngine") {
        if (!m_window.init(title.c_str())) return false;

        // ── input ─────────────────────────────────────────────────────────────
        m_input.install(m_window.handle);
        m_input.onMouseMove = [this](double x, double y) {
            if (m_camActive) m_camera.processMouse(x, y);
        };
        m_input.onScroll = [this](double, double y) {
            if (m_camActive) {
                m_camera.processScroll((float)y);
                // Sync FOV to active camera node immediately on scroll
                _syncFovToNode();
            }
        };

        // ── render pipeline ───────────────────────────────────────────────────
        int initW = 1280, initH = 720;
        glfwGetFramebufferSize(m_window.handle, &initW, &initH);
        if (!m_pipeline.init(getExeDir() + "shaders/", initW, initH)) return false;

        // ── scene ─────────────────────────────────────────────────────────────
        m_scene.init(&m_matLib);

        m_outliner.onImportFBX = [this](const std::string& path) {
            m_scene.importModel(path);
        };

        // ── EngineContext ─────────────────────────────────────────────────────
        m_ctx.window      = m_window.handle;
        m_ctx.scene       = &m_scene;
        m_ctx.renderer    = &m_pipeline.sceneRenderer();
        m_ctx.camera      = &m_camera;
        m_ctx.matLib      = &m_matLib;
        m_ctx.framebuffer = &m_pipeline.framebuffer;
        m_ctx.lighting    = &m_lighting;
        m_ctx.viewport    = &m_vpInfo;
        m_ctx.shadingMode = ViewportShadingMode::Rendered;
        m_ctx.getCubeVerts  = [] { return Primitives::cube();  };
        m_ctx.getPlaneVerts = [] { return Primitives::plane(); };
        m_ctx.drawCubeMesh  = [this] { m_pipeline.cubeMesh().draw();  };
        m_ctx.drawPlaneMesh = [this] { m_pipeline.planeMesh().draw(); };

        // Fix #9: resolve plugin directory relative to exe, not cwd
        const std::string pluginDir = getExeDir() + "plugins";
        m_plugins.loadDirectory(pluginDir);
        m_plugins.initAll(m_ctx);

        // ── viewport ──────────────────────────────────────────────────────────
        m_viewport.gizmo   = &m_gizmoOp;
        m_viewport.fb      = &m_pipeline.framebuffer;
        m_viewport.plugins = &m_plugins;
        m_viewport.ctx     = &m_ctx;

        // ── UI ────────────────────────────────────────────────────────────────
        m_ui.init(m_window.handle);
        NFD_Init();

        m_propertiesPanel.setLibrary(&m_matLib);
        m_propertiesPanel.world = &m_world;

        // Wire SettingsTab
        auto& st = m_propertiesPanel.settings;
        st.camActive      = &m_camActive;
        st.camera         = &m_camera;
        st.framebuffer    = &m_pipeline.framebuffer;
        st.shadowMap      = &m_pipeline.shadowMap;
        st.ssao           = &m_pipeline.ssao;
        st.outline        = &m_pipeline.outline;
        st.ibl            = &m_world.ibl;
        st.bloom          = &m_pipeline.bloomSettings;
        st.grid           = &m_pipeline.grid;

        _setupMenuBar();

        std::cout << "[Engine] Init OK\n";
        return true;
    }

    void run() {
        float lastFrame = 0.0f;
        while (!m_window.shouldClose()) {
            const float now = (float)glfwGetTime();
            const float dt  = now - lastFrame;
            lastFrame       = now;
            _update(dt, now);
            _render();
            m_window.swapAndPoll();
        }
    }

    void shutdown() {
        m_scene.cleanup();
        m_plugins.shutdownAll(m_ctx);
        m_pipeline.cleanup();
        NFD_Quit();
        m_ui.cleanup();
        m_window.terminate();
        std::cout << "[Engine] Shutdown OK\n";
    }

private:
    // ── subsystems ────────────────────────────────────────────────────────────
    Window          m_window;
    InputSystem     m_input;
    Camera          m_camera;
    RenderPipeline  m_pipeline;
    SceneManager    m_scene;
    MaterialLibrary m_matLib;
    LightingData    m_lighting;
    WorldData       m_world;
    UndoStack       m_undo;
    PluginManager   m_plugins;
    EngineContext   m_ctx;

    // ── UI panels ─────────────────────────────────────────────────────────────
    UI                  m_ui;
    MenuBar             m_menuBar;
    StatusBar           m_statusBar;
    Outliner            m_outliner{m_scene};
    ViewportPanel       m_viewport;
    LightPanel          m_lightPanel;
    LogPanel&           m_logPanel = LogPanel::instance();
    PropertiesPanel     m_propertiesPanel;
    PluginManagerWindow m_pluginManagerWin;
    RenderImageWindow   m_renderWin;

    // ── editor state ──────────────────────────────────────────────────────────
    bool         m_camActive      = false;
    bool         m_showOutliner   = true;
    bool         m_showProperties = true;
    bool         m_showLighting   = true;
    bool         m_showPluginMgr  = false;
    ViewportInfo m_vpInfo;
    Gizmo        m_gizmoOp;

    // per-frame edge detection
    bool m_fPrev = false, m_gPrev = false, m_rPrev = false, m_sPrev = false;
    bool m_mousePrev = false, m_zPrev = false, m_yPrev = false, m_delPrev = false;

    // ─────────────────────────────────────────────────────────────────────────
    // Fix #13: FOV sync extracted to avoid duplication between scroll cb & update
    void _syncFovToNode() {
        int camIdx = m_viewport.activeCamIndex;
        auto& objs = m_scene.objectsRw();
        if (camIdx >= 0 && camIdx < (int)objs.size()) {
            CameraComponent* cc = objs[camIdx].camera();
            if (cc) cc->fov = m_camera.targetFov;
        }
    }

    // Fix #1: Input handling extracted from _update
    void _handleInput(float dt) {
        // ── F: toggle fly camera ──────────────────────────────────────────────
        bool fNow = m_input.isKeyDown(GLFW_KEY_F);
        if (fNow && !m_fPrev) {
            m_camActive     = !m_camActive;
            m_ctx.camActive = m_camActive;
            glfwSetInputMode(m_window.handle, GLFW_CURSOR,
                m_camActive ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            if (m_camActive) {
                auto& objs = m_scene.objectsRw();
                int camIdx = m_viewport.activeCamIndex;
                if (camIdx >= 0 && camIdx < (int)objs.size()) {
                    const SceneNode& cn = objs[camIdx];
                    const CameraComponent* cc = cn.camera();
                    m_camera.syncFromNode(cn.position, cn.rotation);
                    m_camera.fov = m_camera.targetFov = cc ? cc->fov : 60.0f;
                }
                m_camera.resetFirstMouse();
            }
        }
        m_fPrev = fNow;

        // ── ESC ───────────────────────────────────────────────────────────────
        if (m_input.isKeyDown(GLFW_KEY_ESCAPE))
            glfwSetWindowShouldClose(m_window.handle, true);

        // ── Delete: delete selected object ────────────────────────────────────
        // Only fires when no ImGui widget is capturing keyboard input
        // (so typing "Del" in a text box doesn't accidentally delete objects).
        bool delNow = m_input.isKeyDown(GLFW_KEY_DELETE);
        if (delNow && !m_delPrev && !ImGui::GetIO().WantCaptureKeyboard)
            if (m_scene.selectedIndex >= 0)
                m_scene.deleteSelected();
        m_delPrev = delNow;

        // ── Ctrl+Z / Ctrl+Y ───────────────────────────────────────────────────
        bool ctrl = m_input.isKeyDown(GLFW_KEY_LEFT_CONTROL) ||
                    m_input.isKeyDown(GLFW_KEY_RIGHT_CONTROL);
        bool zNow = m_input.isKeyDown(GLFW_KEY_Z);
        bool yNow = m_input.isKeyDown(GLFW_KEY_Y);
        if (ctrl && zNow && !m_zPrev) m_undo.undo();
        if (ctrl && yNow && !m_yPrev) m_undo.redo();
        m_zPrev = zNow; m_yPrev = yNow;

        // ── G/R/S: gizmo mode ─────────────────────────────────────────────────
        if (!m_camActive) {
            bool gNow = m_input.isKeyDown(GLFW_KEY_G);
            bool rNow = m_input.isKeyDown(GLFW_KEY_R);
            bool sNow = m_input.isKeyDown(GLFW_KEY_S);
            if (gNow && !m_gPrev) m_gizmoOp.operation = ImGuizmo::TRANSLATE;
            if (rNow && !m_rPrev) m_gizmoOp.operation = ImGuizmo::ROTATE;
            if (sNow && !m_sPrev) m_gizmoOp.operation = ImGuizmo::SCALE;
            m_gPrev = gNow; m_rPrev = rNow; m_sPrev = sNow;
        }
    }

    // Fix #1 & #13: Camera update extracted; single authoritative sync path
    void _updateCamera(float dt) {
        auto& objs = m_scene.objectsRw();
        int camIdx = m_viewport.activeCamIndex;

        if (m_camActive) {
            m_camera.processKeyboard(m_window.handle, dt);

            // Sync free camera back to the active camera node
            if (camIdx >= 0 && camIdx < (int)objs.size()) {
                SceneNode& camNode = objs[camIdx];
                float fovOut;
                m_camera.syncToNode(camNode.position, camNode.rotation, fovOut);
                camNode.m_eulerDirty = true;
                CameraComponent* cc = camNode.camera();
                if (cc) cc->fov = fovOut;
            }
        } else {
            // Smooth FOV zoom interpolation (only when camera not active)
            float t = 1.0f - glm::exp(-m_camera.zoomSmoothness * dt);
            m_camera.fov = glm::mix(m_camera.fov, m_camera.targetFov, t);
        }
    }

    // _handlePicking: GPU-based object selection.
    // Renders each object with a unique color ID into a dedicated FBO,
    // then reads back the single pixel under the cursor — O(1) regardless
    // of scene size, unlike the previous CPU ray-cast loop.
    void _handlePicking() {
        auto& objs = m_scene.objectsRw();
        bool mouseNow = m_input.isMouseDown(GLFW_MOUSE_BUTTON_LEFT);
        if (!m_camActive && !ImGuizmo::IsOver() && mouseNow && !m_mousePrev) {
            if (true) {
                double mx, my;
                m_input.getCursorPos(mx, my);
                bool inVP = mx >= m_vpInfo.x && mx <= m_vpInfo.x + m_vpInfo.w &&
                            my >= m_vpInfo.y && my <= m_vpInfo.y + m_vpInfo.h;
                if (inVP) {
                    float asp = m_vpInfo.aspect();
                    glm::mat4 view = m_camera.getView();
                    glm::mat4 proj = m_camera.getProjection(asp);
                    // Resolve camera matrices from active scene camera if set
                    int camIdx = m_viewport.activeCamIndex;
                    if (camIdx >= 0 && camIdx < (int)objs.size()) {
                        const SceneNode& cn = objs[camIdx];
                        const CameraComponent* cc = cn.camera();
                        float camFov  = cc ? cc->fov     : 60.0f;
                        float camNear = cc ? cc->nearClip : 0.1f;
                        float camFar  = cc ? cc->farClip  : 1000.0f;
                        glm::vec3 front = glm::normalize(cn.rotation * glm::vec3(0,0,-1));
                        view = glm::lookAt(cn.position, cn.position + front, glm::vec3(0,1,0));
                        proj = glm::perspective(glm::radians(camFov), asp, camNear, camFar);
                    }
                    m_scene.selectedIndex = m_pipeline.gpuPicker.pick(
                        (float)mx, (float)my,
                        m_vpInfo.x, m_vpInfo.y, m_vpInfo.w, m_vpInfo.h,
                        view, proj,
                        objs,
                        m_pipeline.cubeMesh(), m_pipeline.planeMesh());
                }
            }
        }
        m_mousePrev = mouseNow;
    }

    // ─────────────────────────────────────────────────────────────────────────
    void _update(float dt, float now) {
        m_ctx.deltaTime = dt;
        m_ctx.totalTime = now;
        m_ctx.camActive = m_camActive;

        _handleInput(dt);

        m_input.dispatch(m_plugins, m_ctx);
        m_plugins.updateAll(m_ctx);

        _updateCamera(dt);   // Fix #13: single sync path, no duplication
        _handlePicking();
    }

    // ─────────────────────────────────────────────────────────────────────────
    void _render() {
        float asp = m_vpInfo.aspect();
        glm::mat4 view, proj;

        // Resolve active camera (scene camera node or free camera)
        const auto& objs = m_scene.objects();
        int camIdx = m_viewport.activeCamIndex;
        if (camIdx >= 0 && camIdx < (int)objs.size()) {
            const SceneNode& camNode = objs[camIdx];
            const CameraComponent* cc = camNode.camera();
            float camFov  = cc ? cc->fov      : 60.0f;
            float camNear = cc ? cc->nearClip  : 0.1f;
            float camFar  = cc ? cc->farClip   : 1000.0f;
            glm::vec3 front = glm::normalize(camNode.rotation * glm::vec3(0, 0, -1));
            view = glm::lookAt(camNode.position, camNode.position + front, glm::vec3(0,1,0));
            proj = glm::perspective(glm::radians(camFov), asp, camNear, camFar);
        } else {
            view = m_camera.getView();
            proj = m_camera.getProjection(asp);
        }

        // Fix #6: pass objectsRw() — renderFrame needs mutable ref for material init
        m_pipeline.renderFrame(
            m_scene.objectsRw(), m_lighting, m_world,
            view, proj, m_camera.position,
            m_scene.selectedIndex,
            m_plugins, m_ctx);

        // ── ImGui frame ───────────────────────────────────────────────────────
        m_ui.beginFrame();
        m_menuBar.draw();
        m_ui.beginDockspace(m_menuBar.lastHeight);
        m_propertiesPanel.processPendingLoads();

        if (m_showOutliner) m_outliner.draw();

        static float fps = 0; fps = ImGui::GetIO().Framerate;
        static int objCount = 0, matCount = 0;
        objCount = m_scene.size();
        matCount = (int)m_matLib.materials.size();
        m_propertiesPanel.settings.fps         = &fps;
        m_propertiesPanel.settings.objectCount = &objCount;
        m_propertiesPanel.settings.matCount    = &matCount;

        if (m_showProperties) m_propertiesPanel.draw(m_scene.objectsRw(), m_scene.selectedIndex);
        m_logPanel.draw();
        if (m_showLighting)   m_lightPanel.draw(m_lighting);

        m_pluginManagerWin.open = m_showPluginMgr;
        m_pluginManagerWin.draw(m_plugins, m_ctx);
        m_showPluginMgr = m_pluginManagerWin.open;

        m_viewport.draw(m_scene.objectsRw(), m_scene.selectedIndex, m_camActive, view, proj);
        m_vpInfo = m_viewport.vpInfo;
        if (m_ctx.viewport) *m_ctx.viewport = m_vpInfo;

        m_renderWin.draw(
            m_propertiesPanel.renderOutput,
            m_scene.objectsRw(),
            [this](int w, int h,
                   const glm::mat4& v, const glm::mat4& p,
                   std::vector<unsigned char>& px) -> bool {
                return m_pipeline.renderOffscreen(
                    m_scene.objectsRw(), m_lighting, m_world,
                    v, p, m_camera.position,
                    m_plugins, m_ctx,
                    w, h, px);
            }
        );

        m_statusBar.draw(m_scene, ImGui::GetIO().Framerate);
        m_ui.endFrame();
    }

    // ─────────────────────────────────────────────────────────────────────────
    void _setupMenuBar() {
        m_menuBar.cb.showOutliner      = &m_showOutliner;
        m_menuBar.cb.showProperties    = &m_showProperties;
        m_menuBar.cb.showLighting      = &m_showLighting;
        m_menuBar.cb.showPluginManager = &m_showPluginMgr;

        m_menuBar.cb.onUndo  = [this]() { m_undo.undo(); };
        m_menuBar.cb.onRedo  = [this]() { m_undo.redo(); };
        m_menuBar.cb.canUndo = [this]() { return m_undo.canUndo(); };
        m_menuBar.cb.canRedo = [this]() { return m_undo.canRedo(); };

        m_menuBar.cb.onExit = [this]() {
            glfwSetWindowShouldClose(m_window.handle, true);
        };

        m_menuBar.cb.onImport = [this]() {
            nfdfilteritem_t filters[] = { {"3D Models", "fbx,obj,gltf,glb"} };
            nfdchar_t* p = nullptr;
            if (NFD_OpenDialog(&p, filters, 1, nullptr) == NFD_OKAY && p) {
                m_scene.importModel(std::string(p));
                NFD_FreePath(p);
            }
        };

        m_menuBar.cb.onSaveScene = [this]() {
            nfdchar_t* p = nullptr;
            nfdfilteritem_t filters[] = { {"AnimEngine Scene", "aes"} };
            if (NFD_SaveDialog(&p, filters, 1, nullptr, "scene.aes") == NFD_OKAY && p) {
                m_scene.saveScene(std::string(p));
                NFD_FreePath(p);
            }
        };

        m_menuBar.cb.onLoadScene = [this]() {
            nfdchar_t* p = nullptr;
            nfdfilteritem_t filters[] = { {"AnimEngine Scene", "aes"} };
            if (NFD_OpenDialog(&p, filters, 1, nullptr) == NFD_OKAY && p) {
                m_scene.loadScene(std::string(p));
                NFD_FreePath(p);
            }
        };

        m_menuBar.cb.onDeleteSelected = [this]() { m_scene.deleteSelected(); };

        m_menuBar.cb.onRenderImage = [this]() {
            m_renderWin.reset();
            m_renderWin.open = true;
        };

        m_menuBar.cb.onRenderAnimation = []() {
            // Coming Soon
        };
    }
};
