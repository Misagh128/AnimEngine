#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <iostream>
#include <unordered_map>
#include "Shader.h"
#include "Mesh.h"
#include "Primitives.h"
#include "Framebuffer.h"
#include "ShadowMap.h"
#include "GBuffer.h"
#include "SSAO.h"
#include "FullscreenQuad.h"
#include "LightGizmo.h"
#include "CameraGizmo.h"
#include "SceneRenderer.h"
#include "SelectionOutline.h"
#include "WorldData.h"
#include "SkyboxRenderer.h"
#include "Bloom.h"
#include "GridRenderer.h"
#include "GPUPicking.h"
#include "../plugin-core/PluginManager.h"
#include "../plugin-core/EngineContext.h"

// ─── RenderPipeline ───────────────────────────────────────────────────────────
// Owns all GPU resources and orchestrates the multi-pass render loop.

class RenderPipeline {
public:
    // ── public subsystems (settings panels wire into these) ───────────────────
    Framebuffer           framebuffer;
    ShadowMap             shadowMap;
    GBuffer               gbuffer;
    SSAO                  ssao;
    SelectionOutline      outline;
    SkyboxRenderer        skybox;
    Bloom                 bloom;
    BloomSettings         bloomSettings;
    GridRenderer          grid;
    GPUPicking            gpuPicker;

    bool init(const std::string& shaderDir, int initialW = 800, int initialH = 600) {
        auto load = [&](Shader& s, const std::string& v, const std::string& f) {
            if (!s.loadFromFile(shaderDir + v, shaderDir + f)) {
                std::cerr << "[RenderPipeline] Failed: " << v << "\n";
                return false;
            }
            return true;
        };

        if (!load(m_pbrShader,      "pbr.vert",        "pbr.frag"))       return false;
        if (!load(m_depthShader,    "depth.vert",      "depth.frag"))     return false;
        if (!load(m_gbufferShader,  "gbuffer.vert",    "gbuffer.frag"))   return false;
        if (!load(m_ssaoShader,     "quad.vert",       "ssao.frag"))      return false;
        if (!load(m_ssaoBlurShader, "quad.vert",       "ssao_blur.frag")) return false;

        m_cubeMesh.init(Primitives::cube());
        m_planeMesh.init(Primitives::plane());
        m_lightGizmo.init();
        m_cameraGizmo.init();
        m_quad.init();

        // FIX D3: Use actual window dimensions, not hardcoded 800×600.
        framebuffer.init(initialW, initialH);
        shadowMap.init();
        gbuffer.init(initialW, initialH);
        ssao.init(initialW, initialH);
        outline.init(initialW, initialH);
        gpuPicker.init(initialW, initialH);

        m_sceneRenderer.init(
            &m_pbrShader, &m_depthShader, &m_gbufferShader,
            &m_ssaoShader, &m_ssaoBlurShader,
            &m_cubeMesh, &m_planeMesh, &m_lightGizmo, &m_cameraGizmo,
            &shadowMap, &gbuffer, &ssao, &m_quad);

        if (!grid.init(shaderDir))
            std::cerr << "[RenderPipeline] Grid shader failed (non-fatal)\n";

        if (!skybox.init(shaderDir))
            std::cerr << "[RenderPipeline] Skybox shader failed (non-fatal)\n";
        if (!bloom.init(shaderDir))
            std::cerr << "[RenderPipeline] Bloom shader failed (non-fatal)\n";

        std::cout << "[RenderPipeline] Init OK (" << initialW << "x" << initialH << ")\n";
        return true;
    }

    void renderFrame(std::vector<SceneNode>& objects,
                     LightingData&           lighting,
                     WorldData&              world,
                     const glm::mat4&        view,
                     const glm::mat4&        proj,
                     const glm::vec3&        camPos,
                     int                     selectedIndex,
                     PluginManager&          plugins,
                     EngineContext&          ctx,
                     bool                    hideGizmos   = false,
                     bool                    hideOverlays = false)
    {
        // Resize framebuffers to current viewport
        if (ctx.viewport) {
            const int vw = (int)ctx.viewport->w;
            const int vh = (int)ctx.viewport->h;
            if (vw > 0 && vh > 0) {
                framebuffer.resize(vw, vh);
                gbuffer.resize(vw, vh);
                ssao.resize(vw, vh);
                gpuPicker.resize(vw, vh);
            }
        }

        // Ensure default material for all mesh objects
        if (ctx.matLib)
            for (auto& obj : objects)
                if (obj.type == NodeType::Mesh && obj.materialSlots.empty())
                    obj.materialSlots.push_back(ctx.matLib->defaultMaterial());

        // FIX B1: Build world transform cache once per frame
        m_transformCache.build(objects);
        m_sceneRenderer.setTransformCache(&m_transformCache);

        switch (ctx.shadingMode) {
            case ViewportShadingMode::Wireframe:
                _renderWireframe(objects, view, proj, ctx, selectedIndex, hideOverlays);
                break;
            case ViewportShadingMode::MaterialPreview:
                _renderMaterialPreview(objects, view, proj, selectedIndex, plugins, ctx, hideGizmos, hideOverlays);
                break;
            case ViewportShadingMode::Rendered:
            default:
                _renderFull(objects, lighting, world, view, proj, camPos, selectedIndex, plugins, ctx, hideGizmos, hideOverlays);
                break;
        }
    }

    bool renderOffscreen(std::vector<SceneNode>& objects,
                         LightingData&           lighting,
                         WorldData&              world,
                         const glm::mat4&        view,
                         const glm::mat4&        proj,
                         const glm::vec3&        camPos,
                         PluginManager&          plugins,
                         EngineContext&          ctx,
                         int renderW, int renderH,
                         std::vector<unsigned char>& outPixels)
    {
        const ViewportInfo savedVP = (ctx.viewport) ? *ctx.viewport : ViewportInfo{};
        const ViewportInfo renderVP{ 0, 0, (float)renderW, (float)renderH };
        if (ctx.viewport) *ctx.viewport = renderVP;

        bool ok = true;
        try {
            renderFrame(objects, lighting, world, view, proj, camPos,
                        -1, plugins, ctx, true, true);
        } catch (...) { ok = false; }

        if (ctx.viewport) *ctx.viewport = savedVP;
        if (!ok) return false;

        // Restore FBOs to original viewport dimensions
        {
            const int vw = (int)savedVP.w, vh = (int)savedVP.h;
            if (vw > 0 && vh > 0) {
                framebuffer.resize(vw, vh);
                gbuffer.resize(vw, vh);
                ssao.resize(vw, vh);
            }
        }

        // Readback from the offscreen FBO
        GLuint readFBO = 0;
        glGenFramebuffers(1, &readFBO);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFBO);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D, framebuffer.texture, 0);
        outPixels.resize(renderW * renderH * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, renderW, renderH, GL_RGB, GL_UNSIGNED_BYTE, outPixels.data());
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &readFBO);
        return true;
    }

    SceneRenderer& sceneRenderer() { return m_sceneRenderer; }
    Mesh&          cubeMesh()      { return m_cubeMesh;  }
    Mesh&          planeMesh()     { return m_planeMesh; }

    void cleanup() {
        m_pbrShader.cleanup();  m_depthShader.cleanup();
        m_gbufferShader.cleanup(); m_ssaoShader.cleanup(); m_ssaoBlurShader.cleanup();
        m_cubeMesh.cleanup();   m_planeMesh.cleanup();
        m_lightGizmo.cleanup(); m_cameraGizmo.cleanup();
        m_quad.cleanup();
        framebuffer.cleanup(); shadowMap.cleanup();
        gbuffer.cleanup();     outline.cleanup(); ssao.cleanup();
        skybox.cleanup();      bloom.cleanup();
        grid.cleanup();
        gpuPicker.cleanup();
    }

private:
    Shader         m_pbrShader, m_depthShader, m_gbufferShader;
    Shader         m_ssaoShader, m_ssaoBlurShader;
    Mesh           m_cubeMesh, m_planeMesh;
    LightGizmo     m_lightGizmo;
    CameraGizmo    m_cameraGizmo;
    FullscreenQuad m_quad;
    SceneRenderer  m_sceneRenderer;
    WorldTransformCache m_transformCache;   // FIX B1


    // ── Wireframe mode ────────────────────────────────────────────────────────
    void _renderWireframe(std::vector<SceneNode>& objects,
                          const glm::mat4& view, const glm::mat4& proj,
                          EngineContext& ctx, int selectedIndex,
                          bool hideOverlays)
    {
        framebuffer.bind();
        glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

        m_pbrShader.use();
        m_pbrShader.setMat4("view",       view);
        m_pbrShader.setMat4("projection", proj);
        m_pbrShader.setInt ("sunEnabled", 0);
        m_pbrShader.setInt ("ssaoEnabled", 0);
        m_pbrShader.setInt ("shadowEnabled", 0);
        m_pbrShader.setInt ("iblEnabled", 0);
        m_pbrShader.setInt ("numPointLights", 0);
        m_pbrShader.setVec3("baseColor",  glm::vec3(0.7f));
        m_pbrShader.setFloat("metallic",  0.0f);
        m_pbrShader.setFloat("roughness", 1.0f);
        m_pbrShader.setInt ("useTexture", 0);
        m_pbrShader.setInt ("isEmissive", 0);
        m_pbrShader.setFloat("ambientIntensity", 1.0f);

        for (auto& obj : objects) {
            if (!obj.visible || obj.type != NodeType::Mesh) continue;
            m_pbrShader.setMat4("model", m_transformCache.get(obj.id));
            if (!obj.subMeshes.empty())
                for (auto& sub : obj.subMeshes) sub.draw();
            else if (obj.isPlane()) m_planeMesh.draw();
            else                    m_cubeMesh.draw();
        }

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        if (!hideOverlays) {
            grid.draw(view, proj);
            const SceneNode* sel = (selectedIndex >= 0 && selectedIndex < (int)objects.size())
                ? &objects[selectedIndex] : nullptr;
        }
        framebuffer.unbind();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
    }

    // ── MaterialPreview mode ──────────────────────────────────────────────────
    void _renderMaterialPreview(std::vector<SceneNode>& objects,
                                const glm::mat4& view, const glm::mat4& proj,
                                int selectedIndex,
                                PluginManager& plugins, EngineContext& ctx,
                                bool hideGizmos, bool hideOverlays)
    {
        framebuffer.bind();
        glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        m_sceneRenderer.materialPreviewPass(objects, view, proj, selectedIndex,
                                            framebuffer.width, framebuffer.height,
                                            hideGizmos);
        if (!hideOverlays) {
            grid.draw(view, proj);
            const SceneNode* sel = (selectedIndex >= 0 && selectedIndex < (int)objects.size())
                ? &objects[selectedIndex] : nullptr;
        }
        plugins.renderSceneAll(ctx, view, proj);
        framebuffer.unbind();

        if (!hideOverlays)
            outline.render(objects, selectedIndex,
                           framebuffer.fbo, framebuffer.texture,
                           framebuffer.width, framebuffer.height,
                           view, proj,
                           [this]{ m_cubeMesh.draw(); },
                           [this]{ m_planeMesh.draw(); });

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
    }

    // ── Rendered mode — full PBR pipeline ────────────────────────────────────
    void _renderFull(std::vector<SceneNode>& objects,
                     LightingData& lighting, WorldData& world,
                     const glm::mat4& view, const glm::mat4& proj,
                     const glm::vec3& camPos, int selectedIndex,
                     PluginManager& plugins, EngineContext& ctx,
                     bool hideGizmos, bool hideOverlays)
    {
        m_sceneRenderer.shadowPass(objects, lighting);
        m_sceneRenderer.gbufferPass(objects, view, proj, framebuffer.width, framebuffer.height);
        m_sceneRenderer.ssaoPass(proj);

        framebuffer.bind();
        if (world.mode == SurfaceMode::EnvironmentTexture && world.envTexture.loaded)
            glClearColor(0, 0, 0, 1);
        else
            glClearColor(world.skyColor.r, world.skyColor.g, world.skyColor.b, 1);
        glStencilMask(0xFF);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        m_sceneRenderer.mainPass(objects, lighting, world, view, proj, camPos,
                                 selectedIndex,
                                 framebuffer.width, framebuffer.height,
                                 hideGizmos);
        skybox.draw(world, view, proj);

        if (bloomSettings.enabled) {
            framebuffer.unbind();
            bloom.setSceneTexture(framebuffer.texture, framebuffer.width, framebuffer.height);
            bloom.apply(bloomSettings, framebuffer.texture, framebuffer.width, framebuffer.height);
            framebuffer.bind();
        }

        if (!hideOverlays) {
            grid.draw(view, proj);
            const SceneNode* sel = (selectedIndex >= 0 && selectedIndex < (int)objects.size())
                ? &objects[selectedIndex] : nullptr;
        }
        plugins.renderSceneAll(ctx, view, proj);
        framebuffer.unbind();

        if (!hideOverlays)
            outline.render(objects, selectedIndex,
                           framebuffer.fbo, framebuffer.texture,
                           framebuffer.width, framebuffer.height,
                           view, proj,
                           [this]{ m_cubeMesh.draw(); },
                           [this]{ m_planeMesh.draw(); });

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
    }
};
