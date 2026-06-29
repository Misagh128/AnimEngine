#pragma once
#include <string>
#include <vector>
#include <memory>
#include <filesystem>
#include <iostream>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "Mesh.h"
#include "Material.h"
#include "Texture.h"
#include "MaterialLibrary.h"
#include "../scene/SceneNode.h"

namespace fs = std::filesystem;

struct LoadedModel {
    std::vector<SubMesh>                   subMeshes;
    std::vector<std::shared_ptr<Material>> materials;
    std::string                            sceneName;
    glm::vec3                              boundMin  = glm::vec3( 1e30f);
    glm::vec3                              boundMax  = glm::vec3(-1e30f);
    bool                                   success   = false;
    std::string                            error;

    std::vector<float>        cpuVerts;
    std::vector<unsigned int> cpuIndices;
    std::string               importPath;
};

class ModelLoader {
public:
    static bool load(const std::string& path,
                     MaterialLibrary&   matLib,
                     LoadedModel&       out)
    {
        out = LoadedModel{};
        out.importPath = path;

        Assimp::Importer importer;

        // Fix #6: ConvertToLeftHanded is only correct for FBX files.
        // For GLTF/GLB (which are already Y-up right-handed) and OBJ,
        // applying it mirrors the geometry along the Z axis — making
        // imported models appear reflected. Detect format by extension.
        fs::path extPath(path);
        std::string ext = extPath.extension().string();
        // Convert to lowercase for comparison
        for (auto& c : ext) c = (char)std::tolower((unsigned char)c);
        bool isFBX = (ext == ".fbx");

        unsigned int flags =
            aiProcess_Triangulate           |
            aiProcess_GenSmoothNormals      |
            aiProcess_CalcTangentSpace      |
            aiProcess_JoinIdenticalVertices |
            aiProcess_SortByPType;
        if (isFBX) flags |= aiProcess_ConvertToLeftHanded;

        const aiScene* scene = importer.ReadFile(path, flags);

        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            out.error   = importer.GetErrorString();
            out.success = false;
            std::cerr << "[ModelLoader] Error: " << out.error << "\n";
            return false;
        }

        fs::path dir = fs::path(path).parent_path();

        out.sceneName = extractName(scene, path);

        // ── extract materials ─────────────────────────
        extractMaterials(scene, dir, matLib, out);

        // ── process meshes ────────────────────────────
        processNode(scene->mRootNode, scene, out);

        out.success = true;
        std::cout << "[ModelLoader] Loaded: " << path
                  << "  name=\""    << out.sceneName << "\""
                  << "  submeshes=" << out.subMeshes.size()
                  << "  mats="      << out.materials.size()
                  << "\n";
        return true;
    }

    static SceneNode buildNode(LoadedModel& model, MaterialLibrary& matLib)
    {
        SceneNode node;
        node.type       = NodeType::Mesh;
        node.name       = model.sceneName;
        auto* mc = node.addComponent<MeshComponent>();
        mc->source     = MeshComponent::Source::Imported;
        mc->importPath = model.importPath;

        if (!model.cpuVerts.empty()) {
            node.cpuVerts   = std::move(model.cpuVerts);
            node.cpuIndices = std::move(model.cpuIndices);
        }

        node.subMeshes  = std::move(model.subMeshes);

        for (auto& mat : model.materials)
            node.materialSlots.push_back(mat);

        if (node.materialSlots.empty())
            node.materialSlots.push_back(matLib.defaultMaterial());

        node.activeMaterialIndex = 0;

        node.internalScale = 0.5f;
        node.scale         = glm::vec3(1.0f);

        glm::vec3 hs    = (model.boundMax - model.boundMin) * 0.5f * node.internalScale;
        float     maxHs = glm::max(hs.x, glm::max(hs.y, hs.z));
        if (maxHs > 10.0f)
            node.scale = glm::vec3(5.0f / maxHs);

        // FBX correction: rotate X+90 then Y+180 so mesh faces forward.
        // Stored as internalRotation — not shown in the transform panel.
        glm::quat rotX = glm::angleAxis(glm::radians(90.0f),  glm::vec3(1,0,0));
        glm::quat rotY = glm::angleAxis(glm::radians(180.0f), glm::vec3(0,1,0));
        node.internalRotation = rotY * rotX;

        return node;
    }

private:

    static std::string extractName(const aiScene* scene, const std::string& filePath)
    {

        if (scene->mName.length > 0) {
            std::string n = scene->mName.C_Str();
            if (n != "Scene" && n != "ROOT" && n != "RootNode" && !n.empty())
                return n;
        }

        if (scene->mNumMeshes > 0 && scene->mMeshes[0]->mName.length > 0) {
            std::string n = scene->mMeshes[0]->mName.C_Str();
            if (!n.empty() && n != "Mesh") return n;
        }

        if (scene->mRootNode) {

            if (scene->mRootNode->mNumChildren > 0) {
                std::string n = scene->mRootNode->mChildren[0]->mName.C_Str();
                if (!n.empty() && n != "Scene" && n != "RootNode")
                    return n;
            }
            std::string n = scene->mRootNode->mName.C_Str();
            if (!n.empty() && n != "Scene" && n != "RootNode")
                return n;
        }

        return fs::path(filePath).stem().string();
    }

    // ── extract materials ─────────────────────────────────────────────────────
    static void extractMaterials(const aiScene*  scene,
                                 const fs::path& dir,
                                 MaterialLibrary& matLib,
                                 LoadedModel&    out)
    {
        for (unsigned int i = 0; i < scene->mNumMaterials; i++) {
            aiMaterial* aiMat = scene->mMaterials[i];
            auto mat = matLib.create();

            aiString aiName;
            if (aiMat->Get(AI_MATKEY_NAME, aiName) == AI_SUCCESS && aiName.length > 0)
                mat->name = aiName.C_Str();

            aiColor4D diffuse(1, 1, 1, 1);
            aiMat->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse);
            mat->color = glm::vec3(diffuse.r, diffuse.g, diffuse.b);

            // metallic / roughness

            float metallic  = 0.0f;
            float roughness = 0.5f;

            aiMat->Get(AI_MATKEY_METALLIC_FACTOR,  metallic);
            aiMat->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness);

            if (metallic == 0.0f) {
                float reflectivity = 0.0f;
                if (aiMat->Get(AI_MATKEY_REFLECTIVITY, reflectivity) == AI_SUCCESS && reflectivity > 0.0f)
                    metallic = reflectivity;
            }

            if (metallic == 0.0f) {
                float val = 0.0f;

                if (aiMat->Get("$mat.metallicFactor", 0, 0, val) == AI_SUCCESS)
                    metallic = val;
            }

            if (roughness == 0.5f) {
                float shininess = 0.0f;
                if (aiMat->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS && shininess > 0.0f) {

                    roughness = 1.0f - glm::sqrt(glm::clamp(shininess, 0.0f, 900.0f) / 900.0f);
                }
            }

            mat->metallic  = glm::clamp(metallic,  0.0f, 1.0f);
            mat->roughness = glm::clamp(roughness, 0.0f, 1.0f);

            std::cout << "[ModelLoader] Mat[" << i << "] \"" << mat->name
                      << "\"  metallic=" << mat->metallic
                      << "  roughness=" << mat->roughness
                      << "  color=(" << mat->color.r << "," << mat->color.g << "," << mat->color.b << ")\n";

            // textures
            tryLoadTex(aiMat, aiTextureType_DIFFUSE,       dir, mat->albedoTex);
            tryLoadTex(aiMat, aiTextureType_BASE_COLOR,    dir, mat->albedoTex);
            tryLoadTex(aiMat, aiTextureType_NORMALS,       dir, mat->normalTex);
            tryLoadTex(aiMat, aiTextureType_NORMAL_CAMERA, dir, mat->normalTex);

            bool gotORM = tryLoadTex(aiMat, aiTextureType_UNKNOWN, dir, mat->ormTex);
            if (!gotORM) {
                bool r = tryLoadTex(aiMat, aiTextureType_DIFFUSE_ROUGHNESS, dir, mat->roughnessTex);
                bool m = tryLoadTex(aiMat, aiTextureType_METALNESS,         dir, mat->metallicTex);
                bool a = tryLoadTex(aiMat, aiTextureType_AMBIENT_OCCLUSION, dir, mat->aoTex);
                if (r || m || a) mat->ormMode = ORMMode::Separate;
            } else {
                mat->ormMode = ORMMode::Packed;
            }

            if (mat->albedoTex.loaded)
                mat->mode = BaseColorMode::ImageTexture;

            out.materials.push_back(mat);
        }

        if (out.materials.empty()) {
            auto def  = matLib.create("Default");
            out.materials.push_back(def);
        }
    }

    // ── load one texture ──────────────────────────────────────────────────────
    static bool tryLoadTex(aiMaterial*      aiMat,
                           aiTextureType    type,
                           const fs::path&  dir,
                           Texture&         tex)
    {
        if (tex.loaded) return true;
        if (aiMat->GetTextureCount(type) == 0) return false;

        aiString texPath;
        if (aiMat->GetTexture(type, 0, &texPath) != AI_SUCCESS) return false;

        fs::path fullPath = dir / texPath.C_Str();
        if (!fs::exists(fullPath))
            fullPath = dir / fs::path(texPath.C_Str()).filename();
        if (!fs::exists(fullPath)) return false;

        return tex.load(fullPath.string());
    }

    // ── traverse assimp node tree ─────────────────────────────────────────────
    static void processNode(aiNode* node, const aiScene* scene, LoadedModel& out)
    {
        for (unsigned int i = 0; i < node->mNumMeshes; i++) {
            aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
            out.subMeshes.push_back(buildSubMesh(mesh, out));
        }
        for (unsigned int i = 0; i < node->mNumChildren; i++)
            processNode(node->mChildren[i], scene, out);
    }

    // ── aiMesh → SubMesh ──────────────────────────────────────────────────────
    static SubMesh buildSubMesh(aiMesh* mesh, LoadedModel& out)
    {
        std::vector<float>        verts;
        std::vector<unsigned int> idxs;
        verts.reserve(mesh->mNumVertices * 11);
        idxs.reserve(mesh->mNumFaces * 3);

        for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
            glm::vec3 pos(mesh->mVertices[i].x,
                          mesh->mVertices[i].y,
                          mesh->mVertices[i].z);
            verts.push_back(pos.x); verts.push_back(pos.y); verts.push_back(pos.z);

            // bounding box
            out.boundMin = glm::min(out.boundMin, pos);
            out.boundMax = glm::max(out.boundMax, pos);

            // normal
            if (mesh->HasNormals()) {
                verts.push_back(mesh->mNormals[i].x);
                verts.push_back(mesh->mNormals[i].y);
                verts.push_back(mesh->mNormals[i].z);
            } else {
                verts.push_back(0); verts.push_back(1); verts.push_back(0);
            }

            // uv
            if (mesh->mTextureCoords[0]) {
                verts.push_back(mesh->mTextureCoords[0][i].x);
                verts.push_back(mesh->mTextureCoords[0][i].y);
            } else {
                verts.push_back(0); verts.push_back(0);
            }

            // tangent
            if (mesh->HasTangentsAndBitangents()) {
                verts.push_back(mesh->mTangents[i].x);
                verts.push_back(mesh->mTangents[i].y);
                verts.push_back(mesh->mTangents[i].z);
            } else {
                verts.push_back(1); verts.push_back(0); verts.push_back(0);
            }
        }

        for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
            aiFace& f = mesh->mFaces[i];
            for (unsigned int j = 0; j < f.mNumIndices; j++)
                idxs.push_back(f.mIndices[j]);
        }

        if (out.cpuVerts.empty()) {
            out.cpuVerts   = verts;
            out.cpuIndices = idxs;
        }

        SubMesh sub;

        sub.materialIdx = (int)mesh->mMaterialIndex;
        sub.init(verts, idxs);
        return sub;
    }
};