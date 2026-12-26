#include "ModelImporter.h"

#include <stb_image.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>

std::filesystem::path ModelImporter::directory;
std::unordered_map<std::filesystem::path, std::shared_ptr<Texture>>
  ModelImporter::loadedTextures;

ModelData ModelImporter::ImportModel(
  const std::filesystem::path &path, MaterialImportMode mode
) {
  Assimp::Importer importer;

  const aiScene *scene = importer.ReadFile(
    path.string(),
    aiProcess_Triangulate | aiProcess_GenSmoothNormals |
      aiProcess_JoinIdenticalVertices | aiProcess_CalcTangentSpace
  );

  if (
    scene == nullptr || scene->mRootNode == nullptr ||
    (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)
  ) {
    throw std::runtime_error(
      "Failed to load model '" + path.string() +
      "': " + importer.GetErrorString()
    );
  }

  ModelData data;

  ModelImporter::directory = path.parent_path();

  data.meshes.clear();
  data.rootNode = processNode(scene->mRootNode, scene, data);
  processMaterials(scene, data, mode);

  return data;
}

std::shared_ptr<Texture> ModelImporter::processTexture(
  const aiMaterial *material, aiTextureType type, const aiScene *scene
) {
  if (material->GetTextureCount(type) == 0)
    return 0;

  aiString texPath;

  if (material->GetTexture(type, 0, &texPath) != AI_SUCCESS)
    return 0;

  std::string path = texPath.C_Str();

  if (const aiTexture *embedded = scene->GetEmbeddedTexture(path.c_str())) {
    std::string key = "embedded:" + path;

    auto it = ModelImporter::loadedTextures.find(key);
    if (it != ModelImporter::loadedTextures.end())
      return it->second;

    auto texture = processEmbedded(embedded);

    ModelImporter::loadedTextures.emplace(key, texture);

    return texture;
  }

  std::filesystem::path relativePath(path);
  std::filesystem::path fullPath =
    (directory / relativePath).lexically_normal();

  auto it = ModelImporter::loadedTextures.find(fullPath);

  if (it != ModelImporter::loadedTextures.end()) {
    return it->second;
  }

  auto texture = std::make_shared<Texture>(fullPath);

  ModelImporter::loadedTextures.emplace(fullPath, texture);

  return texture;
}
std::shared_ptr<Texture>
ModelImporter::processEmbedded(const aiTexture *embedded) {
  if (embedded->mHeight == 0) {
    int width;
    int height;
    int channels;

    const auto *buffer =
      reinterpret_cast<const unsigned char *>(embedded->pcData);

    unsigned char *data = stbi_load_from_memory(
      buffer, static_cast<int>(embedded->mWidth), &width, &height, &channels, 0
    );

    if (!data) {
      throw std::runtime_error(
        std::string("Failed to load embedded texture:\n") +
        stbi_failure_reason()
      );
    }

    auto texture = std::make_shared<Texture>(data, width, height, channels);

    stbi_image_free(data);

    return texture;
  }

  return std::make_shared<Texture>(
    embedded->pcData, embedded->mWidth, embedded->mHeight, GL_BGRA, GL_RGBA
  );
}

void ModelImporter::processMaterials(
  const aiScene *scene, ModelData &data, MaterialImportMode materialImportMode
) {
  switch (materialImportMode) {
  case MaterialImportMode::Auto:
    for (unsigned int i = 0; i < scene->mNumMaterials; i++) {
      if (isPBRMaterial(scene->mMaterials[i]))
        data.materials.push_back(processPBR(scene->mMaterials[i], scene));
      else
        data.materials.push_back(processPhong(scene->mMaterials[i], scene));
    }
    break;

  case MaterialImportMode::PBR:
    for (unsigned int i = 0; i < scene->mNumMaterials; i++)
      data.materials.push_back(processPBR(scene->mMaterials[i], scene));
    break;

  case MaterialImportMode::Phong:
    for (unsigned int i = 0; i < scene->mNumMaterials; i++)
      data.materials.push_back(processPhong(scene->mMaterials[i], scene));
    break;
  }
}
bool ModelImporter::isPBRMaterial(const aiMaterial *material) {
  aiShadingMode shadingMode;

  if (
    material->Get(AI_MATKEY_SHADING_MODEL, shadingMode) == AI_SUCCESS &&
    shadingMode == aiShadingMode_PBR_BRDF
  ) {
    return true;
  }

  float value;

  if (material->Get(AI_MATKEY_METALLIC_FACTOR, value) == AI_SUCCESS)
    return true;

  if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == AI_SUCCESS)
    return true;

  if (material->GetTextureCount(aiTextureType_METALNESS) > 0)
    return true;

  if (material->GetTextureCount(aiTextureType_DIFFUSE_ROUGHNESS) > 0)
    return true;

  return false;
}
Material
ModelImporter::processPBR(const aiMaterial *material, const aiScene *scene) {
  PBRShaderOptions options;
  int twoSided;
  bool doubleSided = false;

  if (material->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS) {
    doubleSided = (twoSided != 0);
  }
  processAlbedo(material, scene, options.albedo);
  processRoughness(material, scene, options.roughness);
  processMetallic(material, scene, options.metallic);
  processAmbientOcclusion(material, scene, options.ao);
  processNormal(material, scene, options.normal);
  processEmission(material, scene, options.emission);

  return Material::createPBR(options, {}, doubleSided);
}
Material
ModelImporter::processPhong(const aiMaterial *material, const aiScene *scene) {
  PhongShaderOptions options;

  int twoSided;
  bool doubleSided = false;

  if (material->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS) {
    doubleSided = (twoSided != 0);
  }
  processAlbedo(material, scene, options.albedo);
  processSpecularity(material, scene, options.specular);
  processEmission(material, scene, options.emission);

  return Material::createPhong(options, {}, doubleSided);
}

void ModelImporter::processAlbedo(
  const aiMaterial *material, const aiScene *scene, AlbedoOptions &options
) {
  aiColor4D color;

  if (material->Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS) {
    options.baseColor = glm::vec4{color.r, color.g, color.b, color.a};
  }

  if (material->GetTextureCount(aiTextureType_BASE_COLOR) > 0) {
    auto texture = processTexture(material, aiTextureType_BASE_COLOR, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
  }
}
void ModelImporter::processRoughness(
  const aiMaterial *material, const aiScene *scene, RoughnessOptions &options
) {
  float value;

  if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == AI_SUCCESS) {
    options.value = value;
  }

  if (material->GetTextureCount(aiTextureType_DIFFUSE_ROUGHNESS) > 0) {
    auto texture =
      processTexture(material, aiTextureType_DIFFUSE_ROUGHNESS, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
  }
}
void ModelImporter::processMetallic(
  const aiMaterial *material, const aiScene *scene, MetallicOptions &options
) {
  float value;

  if (material->Get(AI_MATKEY_METALLIC_FACTOR, value) == AI_SUCCESS) {
    options.value = value;
  }

  if (material->GetTextureCount(aiTextureType_METALNESS) > 0) {
    auto texture = processTexture(material, aiTextureType_METALNESS, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
  }
}
void ModelImporter::processEmission(
  const aiMaterial *material, const aiScene *scene, EmissionOptions &options
) {
  float value;

  if (material->Get(AI_MATKEY_EMISSIVE_INTENSITY, value) == AI_SUCCESS) {
    options.intensity = value;

    options.enabled = true;
  }

  if (material->GetTextureCount(aiTextureType_EMISSIVE) > 0) {
    auto texture = processTexture(material, aiTextureType_EMISSIVE, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
      options.enabled = true;
    }
  }
}
void ModelImporter::processSpecularity(
  const aiMaterial *material, const aiScene *scene, SpecularOptions &options
) {
  float value;

  if (material->Get(AI_MATKEY_SPECULAR_FACTOR, value) == AI_SUCCESS) {
    options.intensity = value;

    aiColor3D color;
    if (material->Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS) {
      options.color = glm::vec3{color.r, color.g, color.b};
    }

    if (material->Get(AI_MATKEY_SHININESS, value) == AI_SUCCESS) {
      options.shininess = value;
    }
    options.enabled = true;
  }

  if (material->GetTextureCount(aiTextureType_SPECULAR) > 0) {
    auto texture = processTexture(material, aiTextureType_SPECULAR, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
    options.enabled = true;
  }
}
void ModelImporter::processAmbientOcclusion(
  const aiMaterial *material,
  const aiScene *scene,
  AmbientOcclusionOptions &options
) {
  options.value = 1.0f;

  if (material->GetTextureCount(aiTextureType_AMBIENT_OCCLUSION) > 0) {
    auto texture =
      processTexture(material, aiTextureType_AMBIENT_OCCLUSION, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
  }
}

void ModelImporter::processNormal(
  const aiMaterial *material, const aiScene *scene, NormalOptions &options
) {
  if (material->GetTextureCount(aiTextureType_NORMALS) > 0) {
    auto texture = processTexture(material, aiTextureType_NORMALS, scene);

    if (texture) {
      options.texture = texture;
      options.mapEnabled = true;
    }
  }
}

MeshData ModelImporter::processMesh(const aiMesh *mesh, ModelData &modelData) {
  MeshData data = {{}, {}, mesh->mMaterialIndex};
  std::vector<glm::ivec4> vBoneIds;
  std::vector<glm::vec4> vBoneWeights;

  if (mesh->HasBones())
    processBones(mesh, modelData, vBoneIds, vBoneWeights);

  for (auto &w : vBoneWeights) {
    float sum = w.x + w.y + w.z + w.w;
    if (sum > 0.0f)
      w /= sum;
  }

  data.vertices.reserve(mesh->mNumVertices);

  for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
    Vertex vertex(
      glm::vec3(
        mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z
      )
    );

    if (mesh->HasVertexColors(0)) {
      const aiColor4D &c = mesh->mColors[0][i];
      vertex.setColor(glm::vec4(c.r, c.g, c.b, c.a));
    }

    if (mesh->HasNormals()) {
      vertex.setNormal(
        glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z)
      );
    }

    if (mesh->HasTextureCoords(0)) {
      vertex.setUv(
        glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y)
      );
    }

    if (mesh->HasTangentsAndBitangents()) {
      aiVector3D N = mesh->mNormals[i];
      aiVector3D T = mesh->mTangents[i];
      aiVector3D B = mesh->mBitangents[i];

      float w = ((N ^ T) * B) < 0.0f ? -1.0f : 1.0f;

      vertex.setTangent(glm::vec4(T.x, T.y, T.z, w));
    }

    if (mesh->HasBones()) {
      vertex.setBones(vBoneIds[i]);
      vertex.setBoneWeights(vBoneWeights[i]);
    }

    data.vertices.push_back(vertex);
  }

  data.indices.reserve(mesh->mNumFaces * 3);
  for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
    const aiFace &face = mesh->mFaces[i];

    for (unsigned int j = 0; j < face.mNumIndices; j++) {
      data.indices.push_back(face.mIndices[j]);
    }
  }

  return data;
}
void ModelImporter::processBones(
  const aiMesh *mesh,
  ModelData &modelData,
  std::vector<glm::ivec4> &vBoneIds,
  std::vector<glm::vec4> &vBoneWeights
) {
  vBoneIds.assign(mesh->mNumVertices, glm::ivec4(0));
  vBoneWeights.assign(mesh->mNumVertices, glm::vec4(0.0f));

  for (unsigned b = 0; b < mesh->mNumBones; b++) {
    aiBone *bone = mesh->mBones[b];
    std::string name = bone->mName.C_Str();

    int boneId;
    auto it = modelData.bones.find(name);
    if (it == modelData.bones.end()) {
      boneId = static_cast<int>(modelData.bones.size());
      modelData.bones[name] = {boneId, toGlmMat4(bone->mOffsetMatrix)};
    } else {
      boneId = it->second.id;
    }

    for (unsigned w = 0; w < bone->mNumWeights; w++) {
      unsigned vId = bone->mWeights[w].mVertexId;
      float weight = bone->mWeights[w].mWeight;

      for (int slot = 0; slot < 4; slot++) {
        if (vBoneWeights[vId][slot] == 0.0f) {
          vBoneWeights[vId][slot] = weight;
          vBoneIds[vId][slot] = boneId;
          break;
        }
      }
    }
  }
}
NodeId ModelImporter::processNode(
  const aiNode *node,
  const aiScene *scene,
  ModelData &data,
  std::optional<NodeId> parent
) {
  NodeId id = static_cast<NodeId>(data.nodes.size());

  ModelNode modelNode(node->mName.C_Str(), toGlmMat4(node->mTransformation));

  modelNode.setParent(parent);

  modelNode.reserveMeshIndices(node->mNumMeshes);
  modelNode.reserveChildren(node->mNumChildren);

  for (unsigned int i = 0; i < node->mNumMeshes; i++) {
    const unsigned int meshIndex = node->mMeshes[i];
    const aiMesh *mesh = scene->mMeshes[meshIndex];

    modelNode.pushMeshIndice(data.meshes.size());
    data.meshes.push_back(processMesh(mesh, data));
  }

  data.nodes.push_back(modelNode);

  data.nodesByName.emplace(modelNode.getName(), id);

  for (unsigned int i = 0; i < node->mNumChildren; i++) {
    NodeId childId = processNode(node->mChildren[i], scene, data, id);

    data.nodes[id].pushChild(childId);
  }

  return id;
}

glm::mat4 ModelImporter::toGlmMat4(const aiMatrix4x4t<float> &m) {
  return glm::mat4{
    {m.a1, m.b1, m.c1, m.d1},
    {m.a2, m.b2, m.c2, m.d2},
    {m.a3, m.b3, m.c3, m.d3},
    {m.a4, m.b4, m.c4, m.d4},
  };
}