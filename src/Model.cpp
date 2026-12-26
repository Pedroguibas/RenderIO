#include "Model.h"

#include "Vertex.h"
#include "ModelImporter.h"

#include <glm/glm.hpp>
#include <stdexcept>
#include <iostream>
#include <stb_image.h>

std::optional<GLuint> Model::boneBufferSSBO = std::nullopt;

Model::Model(std::vector<Mesh> meshes) : meshes(std::move(meshes)) {
  ModelNode root("root");

  root.reserveMeshIndices(meshes.size());

  rootNode = nodes.size();
  for (std::size_t i = 0; i < meshes.size(); i++) {
    root.pushMeshIndice(static_cast<unsigned int>(i));
  }

  nodes.push_back(root);
  computeBounds();
  if (!Model::boneBufferSSBO.has_value()) {
    GLuint id;
    glGenBuffers(1, &id);
    Model::boneBufferSSBO = id;
  }

  linkBones(rootNode);
}

Model::Model(
  const std::filesystem::path &path, MaterialImportMode materialImportMode
)
: directory(path) {
  loadModel(path, materialImportMode);
}

const std::vector<Mesh> &Model::getMeshes() const noexcept {
  return meshes;
}
std::vector<Mesh> &Model::getMeshes() noexcept {
  return meshes;
}

void Model::draw(Shader &shader) {
  if (bonesMap.size() > 0) {

    const glm::mat4 instance = getTransformMatrix();
    shader.setMat4("model", instance);
    glFrontFace(glm::determinant(glm::mat3(instance)) < 0.0f ? GL_CW : GL_CCW);

    uploadBones();
    drawNodeWithBones(rootNode, shader);
  } else {
    drawNode(rootNode, shader, getTransformMatrix());
  }
}

void Model::loadModel(
  const std::filesystem::path &path, MaterialImportMode materialImportMode
) {
  ModelData data = ModelImporter::ImportModel(path, materialImportMode);

  for (auto &m : data.meshes)
    meshes.emplace_back(
      std::move(m.vertices), std::move(m.indices), m.MaterialIndex
    );

  nodes = std::move(data.nodes);
  rootNode = data.rootNode;
  bonesMap = std::move(data.bones);
  materials = std::move(data.materials);
  nodesByName = std::move(data.nodesByName);

  computeBounds();
  if (!Model::boneBufferSSBO.has_value()) {
    GLuint id;
    glGenBuffers(1, &id);
    Model::boneBufferSSBO = id;
  }
  linkBones(rootNode);
}

void Model::linkBones(NodeId nodeId) {
  ModelNode &node = nodes[nodeId];
  auto it = bonesMap.find(node.getName());
  node.setBoneId(it != bonesMap.end() ? it->second.id : -1);

  for (auto child : node.getChildren())
    linkBones(child);
}

void Model::updateBones(
  NodeId nodeId,
  std::vector<glm::mat4> &transforms,
  const glm::mat4 &parentTransform
) {
  auto &node = nodes[nodeId];
  int boneId = node.getBoneId();
  glm::mat4 worldTransform = parentTransform * node.getMatrix();
  if (boneId > -1)
    transforms[boneId] = worldTransform * bonesMap[node.getName()].offset;

  for (NodeId child : node.getChildren())
    updateBones(child, transforms, worldTransform);
}

void Model::uploadBones() {
  std::vector<glm::mat4> transforms(bonesMap.size(), glm::mat4{1.0f});
  updateBones(rootNode, transforms);

  glBindBuffer(GL_SHADER_STORAGE_BUFFER, Model::boneBufferSSBO.value());
  glBufferData(
    GL_SHADER_STORAGE_BUFFER,
    transforms.size() * sizeof(glm::mat4),
    transforms.data(),
    GL_DYNAMIC_DRAW
  );
  glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, Model::boneBufferSSBO.value());
}

void Model::drawNode(
  const NodeId &nodeId,
  Shader &shader,
  const glm::mat4 &parentTransform,
  std::optional<unsigned int> lastUsedMaterialIndex
) {
  ModelNode node = nodes[nodeId];
  glm::mat4 worldTransform = parentTransform * node.getMatrix();
  shader.setMat4("model", worldTransform);

  glFrontFace(
    glm::determinant(glm::mat3(worldTransform)) < 0.0 ? GL_CW : GL_CCW
  );

  for (auto idx : node.getMeshIndices()) {
    const unsigned int materialIndex = meshes[idx].getMaterialIndex();
    if (!lastUsedMaterialIndex || materialIndex != *lastUsedMaterialIndex) {
      materials[materialIndex].use(shader);
      lastUsedMaterialIndex = materialIndex;
    }

    meshes[idx].draw();
  }

  glFrontFace(GL_CCW);

  for (const auto &n : node.getChildren())
    drawNode(n, shader, worldTransform, lastUsedMaterialIndex);
}

void Model::drawNodeWithBones(
  const NodeId &nodeId,
  Shader &shader,
  std::optional<unsigned int> lastUsedMaterialIndex
) {
  ModelNode node = nodes[nodeId];
  for (auto idx : node.getMeshIndices()) {
    const unsigned int materialIndex = meshes[idx].getMaterialIndex();
    if (!lastUsedMaterialIndex || materialIndex != *lastUsedMaterialIndex) {
      materials[materialIndex].use(shader);
      lastUsedMaterialIndex = materialIndex;
    }

    meshes[idx].draw();
  }

  glFrontFace(GL_CCW);

  for (const auto &n : node.getChildren())
    drawNodeWithBones(n, shader, lastUsedMaterialIndex);
}

glm::mat4 Model::toGlmMat4(const aiMatrix4x4t<float> &m) {
  return glm::mat4{
    {m.a1, m.b1, m.c1, m.d1},
    {m.a2, m.b2, m.c2, m.d2},
    {m.a3, m.b3, m.c3, m.d3},
    {m.a4, m.b4, m.c4, m.d4},
  };
}

ModelNode &Model::getNode(const std::string &name) {
  try {
    return nodes.at(nodesByName.at(name));
  } catch (const std::exception &e) {
    return nodes[rootNode];
  }
}
ModelNode &Model::getNode(NodeId id) {
  return nodes.at(id);
}

void Model::translate(const glm::vec3 &offset) {
  transform.translation += offset;
}
void Model::rotateX(float rad) {
  transform.rotation *= glm::angleAxis(rad, glm::vec3{1.0f, 0.0f, 0.0f});
}
void Model::rotateY(float rad) {
  transform.rotation *= glm::angleAxis(rad, glm::vec3{0.0f, 1.0f, 0.0f});
}
void Model::rotateZ(float rad) {
  transform.rotation *= glm::angleAxis(rad, glm::vec3{0.0f, 0.0f, 1.0f});
}
void Model::scale(const glm::vec3 &scale) {
  transform.scale *= scale;
}
void Model::resetTranslation(const glm::vec3 &offset) {
  transform.translation = offset;
}
void Model::resetRotateX(float rad) {
  transform.rotation = glm::angleAxis(rad, glm::vec3{1.0f, 0.0f, 0.0f});
}
void Model::resetRotateY(float rad) {
  transform.rotation = glm::angleAxis(rad, glm::vec3{0.0f, 1.0f, 0.0f});
}
void Model::resetRotateZ(float rad) {
  transform.rotation = glm::angleAxis(rad, glm::vec3{0.0f, 0.0f, 1.0f});
}
void Model::resetRotation() {
  transform.rotation = glm::quat{1.0f, 0.0f, 0.0f, 0.0f};
}
void Model::resetScale(const glm::vec3 &scale) {
  transform.scale = scale;
}

glm::mat4 Model::getTransformMatrix() const {
  const glm::mat4 T = glm::translate(glm::mat4{1.0f}, transform.translation);

  const glm::mat4 R = glm::mat4_cast(transform.rotation);

  const glm::mat4 S = glm::scale(glm::mat4{1.0f}, transform.scale);

  const glm::mat4 Recenter =
    glm::translate(glm::mat4{1.0f}, -bounds.pivotOffset);

  return T * R * S * Recenter;
}

void Model::computeBounds() {
  bounds.min = glm::vec3{std::numeric_limits<float>::max()};
  bounds.max = glm::vec3{std::numeric_limits<float>::lowest()};

  accumulateBounds(rootNode, glm::mat4{1.0f});

  bounds.pivotOffset = (bounds.min + bounds.max) * 0.5f;
}
void Model::accumulateBounds(NodeId id, const glm::mat4 &parentTransform) {
  const ModelNode &node = nodes[id];

  glm::mat4 worldTransform = parentTransform * node.getMatrix();

  for (auto idx : node.getMeshIndices()) {
    for (const auto &vertex : meshes[idx].getVertices()) {
      glm::vec3 worldPos =
        glm::vec3{worldTransform * glm::vec4(vertex.getPosition(), 1.0f)};

      bounds.min = glm::min(bounds.min, worldPos);
      bounds.max = glm::max(bounds.max, worldPos);
    }
  }

  for (auto child : node.getChildren())
    accumulateBounds(child, worldTransform);
}

const Boundries &Model::getBounds() {
  return bounds;
}
const Transform &Model::getTransform() {
  return transform;
}