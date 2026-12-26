#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include <filesystem>
#include <assimp/scene.h>
#include <memory>
#include "Model.h"
#include "Vertex.h"
#include "ModelNode.h"
#include "Material.h"
#include "Texture.h"

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
    unsigned MaterialIndex;
};

struct ModelData {
    std::vector<MeshData> meshes;
    std::vector<Material> materials;
    std::vector<ModelNode> nodes;
    std::unordered_map<std::string, NodeId> nodesByName;
    NodeId rootNode;
    std::unordered_map<std::string, Bone> bones;
};

class ModelImporter {
  public:
    static ModelData ImportModel(
      const std::filesystem::path &path,
      MaterialImportMode mode = MaterialImportMode::Auto
    );

    ModelImporter() = delete;

  private:
    static std::filesystem::path directory;
    static std::unordered_map<std::filesystem::path, std::shared_ptr<Texture>>
      loadedTextures;

    static std::shared_ptr<Texture> processTexture(
      const aiMaterial *material, aiTextureType type, const aiScene *scene
    );
    static std::shared_ptr<Texture> processEmbedded(const aiTexture *embedded);

    static void processMaterials(
      const aiScene *scene,
      ModelData &data,
      MaterialImportMode materialImportMode = MaterialImportMode::Auto
    );
    static bool isPBRMaterial(const aiMaterial *material);
    static Material
    processPBR(const aiMaterial *material, const aiScene *scene);
    static Material
    processPhong(const aiMaterial *material, const aiScene *scene);

    static void processAlbedo(
      const aiMaterial *material, const aiScene *scene, AlbedoOptions &options
    );
    static void processRoughness(
      const aiMaterial *material,
      const aiScene *scene,
      RoughnessOptions &options
    );
    static void processMetallic(
      const aiMaterial *material, const aiScene *scene, MetallicOptions &options
    );
    static void processEmission(
      const aiMaterial *material, const aiScene *scene, EmissionOptions &options
    );
    static void processSpecularity(
      const aiMaterial *material, const aiScene *scene, SpecularOptions &options
    );
    static void processAmbientOcclusion(
      const aiMaterial *material,
      const aiScene *scene,
      AmbientOcclusionOptions &options
    );
    static void processNormal(
      const aiMaterial *material, const aiScene *scene, NormalOptions &options
    );

    static NodeId processNode(
      const aiNode *node,
      const aiScene *scene,
      ModelData &data,
      std::optional<NodeId> parent = std::nullopt
    );
    static MeshData processMesh(const aiMesh *mesh, ModelData &modelData);
    static void processBones(
      const aiMesh *mesh,
      ModelData &modelData,
      std::vector<glm::ivec4> &vBoneIds,
      std::vector<glm::vec4> &vBoneWeights
    );

    static glm::mat4 toGlmMat4(const aiMatrix4x4t<float> &m);
};