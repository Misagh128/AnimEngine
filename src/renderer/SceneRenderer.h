#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <string>
#include <unordered_map>
#include "Shader.h"
#include "Mesh.h"
#include "LightGizmo.h"
#include "CameraGizmo.h"
#include "Light.h"
#include "Material.h"
#include "ShadowMap.h"
#include "GBuffer.h"
#include "SSAO.h"
#include "FullscreenQuad.h"
#include "../scene/SceneNode.h"
#include "../core/SceneManager.h"
#include "WorldData.h"

// ─── WorldTransformCache ─────────────────────────────────────────────────────
// Per-frame cache of world-space matrices.
// FIX B1: built once by RenderPipeline, read by all passes → O(1) per lookup.
struct WorldTransformCache {
    std::unordered_map<int, glm::mat4> matrices;

    void build(const std::vector<SceneNode>& objects) {
        matrices.clear();
        matrices.reserve(objects.size());
        for (const auto& obj : objects)
            _resolve(obj, objects);
    }

    const glm::mat4& get(int id) const {
        static const glm::mat4 kIdentity(1.0f);
        auto it = matrices.find(id);
        return it != matrices.end() ? it->second : kIdentity;
    }

private:
    void _resolve(const SceneNode& node, const std::vector<SceneNode>& all) {
        if (matrices.count(node.id)) return;
        glm::mat4 local = node.buildModel();
        if (node.parentId < 0) {
            matrices[node.id] = local;
        } else {
            for (const auto& p : all)
                if (p.id == node.parentId) { _resolve(p, all); break; }
            auto it = matrices.find(node.parentId);
            matrices[node.id] = (it != matrices.end() ? it->second : glm::mat4(1.0f)) * local;
        }
    }
};

class SceneRenderer {
public:
    void init(Shader* pbrShader, Shader* depthShader, Shader* gbufferShader,
              Shader* ssaoShader, Shader* ssaoBlurShader,
              Mesh* cubeMesh, Mesh* planeMesh,
              LightGizmo* lightGizmo, CameraGizmo* cameraGizmo,
              ShadowMap* shadowMap, GBuffer* gbuffer,
              SSAO* ssao, FullscreenQuad* quad)
    {
        m_pbr         = pbrShader;
        m_depth       = depthShader;
        m_gbuffer     = gbufferShader;
        m_ssao        = ssaoShader;
        m_ssaoBlur    = ssaoBlurShader;
        m_cubeMesh    = cubeMesh;
        m_planeMesh   = planeMesh;
        m_lightGizmo  = lightGizmo;
        m_cameraGizmo = cameraGizmo;
        m_shadowMap   = shadowMap;
        m_gBuffer     = gbuffer;
        m_ssaoData    = ssao;
        m_quad        = quad;
    }

    void setTransformCache(WorldTransformCache* cache) { m_transformCache = cache; }

    // ── Pass 1: shadow ────────────────────────────────────────────────────────
    void shadowPass(std::vector<SceneNode>& objects, const LightingData& lighting) {
        if (!m_shadowMap->enabled || !lighting.sun.enabled) return;
        glm::vec3 bMin, bMax;
        computeSceneAABB(objects, bMin, bMax);
        m_shadowMap->update(lighting.sun.direction, bMin, bMax);
        m_shadowMap->bindForWrite();
        m_depth->use();
        m_depth->setMat4("lightSpaceMatrix", m_shadowMap->lightSpaceMatrix);
        for (auto& obj : objects) {
            if (!obj.visible || obj.type != NodeType::Mesh) continue;
            m_depth->setMat4("model", _worldMatrix(obj, objects));
            _drawGeometry(obj);
        }
        m_shadowMap->unbindWrite();
    }

    // ── Pass 2: GBuffer (FIX A3: sized to viewport, not SSAO dims) ───────────
    void gbufferPass(std::vector<SceneNode>& objects,
                     const glm::mat4& view, const glm::mat4& proj,
                     int viewportW, int viewportH)
    {
        if (!m_ssaoData->enabled) return;
        m_gBuffer->resize(viewportW, viewportH);
        m_ssaoData->resize(viewportW, viewportH);
        m_gBuffer->bind();
        m_gbuffer->use();
        m_gbuffer->setMat4("view",       view);
        m_gbuffer->setMat4("projection", proj);
        for (auto& obj : objects) {
            if (!obj.visible || obj.type != NodeType::Mesh) continue;
            m_gbuffer->setMat4("model", _worldMatrix(obj, objects));
            _drawGeometry(obj);
        }
        m_gBuffer->unbind();
    }

    // ── Pass 3: SSAO ──────────────────────────────────────────────────────────
    void ssaoPass(const glm::mat4& proj) {
        if (!m_ssaoData->enabled) return;
        glm::mat4 projInv = glm::inverse(proj);
        m_ssaoData->bindSSAOFBO();
        glDisable(GL_DEPTH_TEST);
        m_ssao->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_gBuffer->normalTex);
        m_ssao->setInt("gNormal", 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, m_gBuffer->depthTex);
        m_ssao->setInt("gDepth", 1);
        m_ssaoData->bindNoise(2);
        m_ssao->setInt("texNoise", 2);
        m_ssao->setMat4 ("projection",       proj);
        m_ssao->setMat4 ("projectionInverse", projInv);
        glm::vec2 noiseScale((float)m_ssaoData->width / 4.f,
                             (float)m_ssaoData->height / 4.f);
        m_ssao->setVec2 ("noiseScale", noiseScale);
        m_ssaoData->uploadKernel(m_ssao->id);
        m_ssao->setFloat("radius", m_ssaoData->radius);
        m_ssao->setFloat("bias",   m_ssaoData->bias);
        m_quad->draw();
        m_ssaoData->unbindFBO();
        if (m_ssaoData->blur) {
            m_ssaoData->bindBlurFBO();
            m_ssaoBlur->use();
            m_ssaoData->bindRaw(0);
            m_ssaoBlur->setInt("ssaoInput", 0);
            m_quad->draw();
            m_ssaoData->unbindFBO();
        }
        glEnable(GL_DEPTH_TEST);
    }

    // ── Pass 4: main PBR ──────────────────────────────────────────────────────
    void mainPass(std::vector<SceneNode>& objects,
                  const LightingData& lighting, const WorldData& world,
                  const glm::mat4& view, const glm::mat4& proj,
                  const glm::vec3& camPos,
                  int selectedIndex, int viewportW, int viewportH,
                  bool hideGizmos = false)
    {
        std::vector<const SceneNode*> pointLights;
        for (auto& obj : objects) {
            if (obj.type != NodeType::PointLight || !obj.visible) continue;
            const LightComponent* lc = obj.light();
            if (lc && lc->enabled && lc->on) pointLights.push_back(&obj);
        }
        if ((int)pointLights.size() > MAX_POINT_LIGHTS) {
            static int s_lastWarn = -1;
            if ((int)pointLights.size() != s_lastWarn) {
                std::cerr << "[SceneRenderer] WARNING: " << pointLights.size()
                          << " point lights, max is " << MAX_POINT_LIGHTS << "\n";
                s_lastWarn = (int)pointLights.size();
            }
        }
        m_pbr->use();
        m_pbr->setMat4("view",             view);
        m_pbr->setMat4("projection",       proj);
        m_pbr->setMat4("lightSpaceMatrix", m_shadowMap->lightSpaceMatrix);
        _uploadLighting(lighting, pointLights, camPos);
        _uploadShadowUniforms();
        _uploadSSAOUniforms(viewportW, viewportH);
        _uploadIBLUniforms(world);
        m_shadowMap->bindTexture(6);
        m_pbr->setInt("shadowMap", 6);
        m_ssaoData->bindResult(7);
        m_pbr->setInt("ssaoTex", 7);
        _renderMeshes(objects);
        if (!hideGizmos) {
            _renderLightGizmos (objects, selectedIndex, view, proj);
            _renderCameraGizmos(objects, selectedIndex, view, proj);
        }
    }

    // ── Pass 4b: MaterialPreview ──────────────────────────────────────────────
    void materialPreviewPass(std::vector<SceneNode>& objects,
                             const glm::mat4& view, const glm::mat4& proj,
                             int selectedIndex, int, int,
                             bool hideGizmos = false)
    {
        m_pbr->use();
        m_pbr->setMat4("view",             view);
        m_pbr->setMat4("projection",       proj);
        m_pbr->setInt  ("sunEnabled",       0);
        m_pbr->setInt  ("shadowEnabled",    0);
        m_pbr->setInt  ("ssaoEnabled",      0);
        m_pbr->setInt  ("iblEnabled",       0);
        m_pbr->setInt  ("numPointLights",   0);
        m_pbr->setFloat("ambientIntensity", 1.0f);
        m_pbr->setMat4 ("lightSpaceMatrix", glm::mat4(1.0f));
        _renderMeshes(objects);
        if (!hideGizmos) {
            _renderLightGizmos (objects, selectedIndex, view, proj);
            _renderCameraGizmos(objects, selectedIndex, view, proj);
        }
    }

private:
    Shader*              m_pbr         = nullptr;
    Shader*              m_depth       = nullptr;
    Shader*              m_gbuffer     = nullptr;
    Shader*              m_ssao        = nullptr;
    Shader*              m_ssaoBlur    = nullptr;
    Mesh*                m_cubeMesh    = nullptr;
    Mesh*                m_planeMesh   = nullptr;
    LightGizmo*          m_lightGizmo  = nullptr;
    CameraGizmo*         m_cameraGizmo = nullptr;
    ShadowMap*           m_shadowMap   = nullptr;
    GBuffer*             m_gBuffer     = nullptr;
    SSAO*                m_ssaoData    = nullptr;
    FullscreenQuad*      m_quad        = nullptr;
    WorldTransformCache* m_transformCache = nullptr;

    const glm::mat4& _worldMatrix(const SceneNode& obj,
                                   const std::vector<SceneNode>& all) const {
        if (m_transformCache) return m_transformCache->get(obj.id);
        m_fallback = obj.buildWorldModel(all);
        return m_fallback;
    }
    mutable glm::mat4 m_fallback{ 1.0f };

    void _drawGeometry(const SceneNode& obj) const {
        if (!obj.subMeshes.empty()) {
            for (const auto& sub : obj.subMeshes) sub.draw();
        } else if (obj.isPlane()) {
            m_planeMesh->draw();
        } else {
            m_cubeMesh->draw();
        }
    }

    void _renderMeshes(std::vector<SceneNode>& objects) {
        for (auto& obj : objects) {
            if (!obj.visible || obj.type != NodeType::Mesh) continue;
            m_pbr->setMat4("model", _worldMatrix(obj, objects));
            if (!obj.subMeshes.empty()) {
                for (int si = 0; si < (int)obj.subMeshes.size(); si++) {
                    const Material* mat = obj.materialForSubMesh(si);
                    if (mat) _bindMaterial(*mat);
                    obj.subMeshes[si].draw();
                }
            } else {
                const Material* mat = obj.activeMaterial();
                if (mat) { _bindMaterial(*mat); _drawGeometry(obj); }
            }
        }
    }

    void _bindMaterial(const Material& mat) {
        const bool useTex = (mat.mode == BaseColorMode::ImageTexture && mat.albedoTex.loaded);
        m_pbr->setInt("useTexture",      useTex ? 1 : 0);
        m_pbr->setInt("hasNormalMap",    0);
        m_pbr->setInt("hasORMMap",       0);
        m_pbr->setInt("hasAOMap",        0);
        m_pbr->setInt("hasRoughnessMap", 0);
        m_pbr->setInt("hasMetallicMap",  0);
        if (useTex) {
            mat.albedoTex.bind(0); m_pbr->setInt("albedoTex", 0);
            if (mat.normalTex.loaded)    { mat.normalTex.bind(1);    m_pbr->setInt("normalTex",    1); m_pbr->setInt("hasNormalMap",    1); }
            if (mat.ormMode == ORMMode::Packed && mat.ormTex.loaded) {
                mat.ormTex.bind(2); m_pbr->setInt("ormTex", 2); m_pbr->setInt("hasORMMap", 1);
            } else {
                if (mat.aoTex.loaded)        { mat.aoTex.bind(3);        m_pbr->setInt("aoTex",        3); m_pbr->setInt("hasAOMap",        1); }
                if (mat.roughnessTex.loaded) { mat.roughnessTex.bind(4); m_pbr->setInt("roughnessTex", 4); m_pbr->setInt("hasRoughnessMap", 1); }
                if (mat.metallicTex.loaded)  { mat.metallicTex.bind(5);  m_pbr->setInt("metallicTex",  5); m_pbr->setInt("hasMetallicMap",  1); }
            }
        } else {
            m_pbr->setVec3("baseColor", mat.color);
        }
        m_pbr->setFloat("metallic",  mat.metallic);
        m_pbr->setFloat("roughness", mat.roughness);
        const bool emissive = mat.isEmissive();
        m_pbr->setInt("isEmissive", emissive ? 1 : 0);
        if (emissive) {
            m_pbr->setVec3 ("emissionColor",    mat.emissionColor);
            m_pbr->setFloat("emissionStrength", mat.emissionStrength);
        }
    }

    void _renderLightGizmos(const std::vector<SceneNode>& objects, int selectedIndex,
                            const glm::mat4& view, const glm::mat4& proj) {
        for (int i = 0; i < (int)objects.size(); i++) {
            const auto& obj = objects[i];
            if (!obj.visible || obj.type != NodeType::PointLight) continue;
            const LightComponent* lc = obj.light();
            glm::vec3 col = (i == selectedIndex)
                ? glm::vec3(1.0f, 0.6f, 0.0f)
                : (lc ? lc->color : glm::vec3(1.0f));
            m_lightGizmo->draw(obj.position, col, view, proj);
        }
    }

    void _renderCameraGizmos(const std::vector<SceneNode>& objects, int selectedIndex,
                             const glm::mat4& view, const glm::mat4& proj) {
        if (!m_cameraGizmo) return;
        for (int i = 0; i < (int)objects.size(); i++) {
            const auto& obj = objects[i];
            if (!obj.visible || obj.type != NodeType::Camera) continue;
            m_cameraGizmo->draw(obj.position, obj.rotation, i == selectedIndex, view, proj);
        }
    }

    void _uploadLighting(const LightingData& lighting,
                         const std::vector<const SceneNode*>& pointLights,
                         const glm::vec3& camPos)
    {
        m_pbr->setVec3 ("viewPos",          camPos);
        m_pbr->setFloat("ambientIntensity", lighting.ambientIntensity);
        m_pbr->setInt  ("sunEnabled",       lighting.sun.enabled ? 1 : 0);
        m_pbr->setVec3 ("sunDir",           lighting.sun.direction);
        m_pbr->setVec3 ("sunColor",         lighting.sun.color);
        m_pbr->setFloat("sunIntensity",     lighting.sun.intensity);
        const int numPL = std::min((int)pointLights.size(), MAX_POINT_LIGHTS);
        m_pbr->setInt("numPointLights", numPL);
        for (int i = 0; i < numPL; i++) {
            const SceneNode*      pl = pointLights[i];
            const LightComponent* lc = pl->light();
            const std::string     si = std::to_string(i);
            const glm::vec3 color     = lc ? lc->color     : glm::vec3(1.0f);
            const float     intensity = lc ? lc->intensity  : 5.0f;
            const float     radius    = lc ? lc->radius     : 10.0f;
            glUniform3fv(m_pbr->location(("plPos["       + si + "]").c_str()), 1, glm::value_ptr(pl->position));
            glUniform3fv(m_pbr->location(("plColor["     + si + "]").c_str()), 1, glm::value_ptr(color));
            glUniform1f (m_pbr->location(("plIntensity[" + si + "]").c_str()), intensity);
            glUniform1f (m_pbr->location(("plRadius["    + si + "]").c_str()), radius);
            glUniform1i (m_pbr->location(("plEnabled["   + si + "]").c_str()), 1);
        }
    }

    void _uploadShadowUniforms() {
        m_pbr->setInt  ("shadowEnabled", m_shadowMap->enabled ? 1 : 0);
        m_pbr->setInt  ("pcfRadius",     m_shadowMap->pcfRadius);
        m_pbr->setFloat("shadowBias",    m_shadowMap->bias);
    }

    void _uploadSSAOUniforms(int w, int h) {
        m_pbr->setInt  ("ssaoEnabled", m_ssaoData->enabled ? 1 : 0);
        m_pbr->setFloat("ssaoPower",   m_ssaoData->power);
        glUniform2f(m_pbr->location("screenSize"), (float)w, (float)h);
    }

    void _uploadIBLUniforms(const WorldData& world) {
        const bool iblActive = world.ibl.enabled
                            && world.mode == SurfaceMode::EnvironmentTexture
                            && world.envTexture.loaded;
        m_pbr->setInt  ("iblEnabled",   iblActive ? 1 : 0);
        m_pbr->setFloat("iblIntensity", world.ibl.intensity);
        m_pbr->setFloat("iblExposure",  world.ibl.exposure);
        m_pbr->setVec3 ("skyColor",     world.skyColor);
        m_pbr->setFloat("envStrength",  world.envStrength);
        m_pbr->setVec3 ("envRotation",  glm::vec3(
            glm::radians(world.envRotation.x),
            glm::radians(world.envRotation.y),
            glm::radians(world.envRotation.z)));
        if (iblActive) {
            glActiveTexture(GL_TEXTURE8);
            glBindTexture(GL_TEXTURE_2D, world.envTexture.id);
            m_pbr->setInt("envMap", 8);
            glActiveTexture(GL_TEXTURE9);
            glBindTexture(GL_TEXTURE_2D, world.envTexture.id);
            m_pbr->setInt("envMapPrefilter", 9);
            int maxLevel = 0;
            glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, &maxLevel);
            m_pbr->setInt("hasPrefilterMap", maxLevel > 0 ? 1 : 0);
            glActiveTexture(GL_TEXTURE0);
        }
    }
};
