#include "Mesh.h"

#include <stdexcept>

Mesh::Mesh(
  const vector<Vertex> &vertices,
  const vector<unsigned int> &indices,
  unsigned int materialIndex
)
: vertices(vertices),
  indices(indices),
  materialIndex(materialIndex) {

  if (vertices.empty()) {
    throw std::invalid_argument("Mesh requires at least one vertex");
  }

  if (indices.empty()) {
    throw std::invalid_argument("Mesh requires at least one index");
  }

  if (
    indices.size() >
    static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())
  ) {
    throw std::overflow_error("Mesh has too many indices");
  }

  const Vertex &first = vertices.front();

  std::vector<VertexGPU> vertexes{};

  vertexes.reserve(vertices.size());
  for (const Vertex &vertex : vertices) {
    if (
      vertex.hasColor() != first.hasColor() ||
      vertex.hasUv() != first.hasUv() ||
      vertex.hasNormal() != first.hasNormal() ||
      vertex.hasTangent() != first.hasTangent() ||
      vertex.hasBones() != first.hasBones()
    ) {
      throw std::invalid_argument(
        "All mesh vertices must have the same layout"
      );
    } else {
      vertexes.emplace_back(vertex.toGpu());
    }
  }

  indiceCount = static_cast<GLsizei>(indices.size());

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glGenBuffers(1, &EBO);

  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);

  glBufferData(
    GL_ARRAY_BUFFER,
    vertexes.size() * sizeof(VertexGPU),
    vertexes.data(),
    GL_STATIC_DRAW
  );

  GLsizei stride = sizeof(VertexGPU);

  addAttribute(
    0, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, position)
  );

  addAttribute(
    1, 4, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, color)
  );

  addAttribute(
    2, 2, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, uv)
  );

  addAttribute(
    3, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, normal)
  );

  addAttribute(
    4, 4, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, tangent)
  );

  glEnableVertexAttribArray(5);
  glVertexAttribIPointer(
    5, 4, GL_INT, stride, (void *)offsetof(VertexGPU, bones)
  );
  addAttribute(
    6, 4, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(VertexGPU, boneWeights)
  );

  hasBones = first.hasBones();

  glBufferData(
    GL_ELEMENT_ARRAY_BUFFER,
    indices.size() * sizeof(indices.at(0)),
    indices.data(),
    GL_STATIC_DRAW
  );

  glBindVertexArray(0);
}
Mesh::~Mesh() {
  glDeleteVertexArrays(1, &VAO);
  glDeleteBuffers(1, &VBO);
  glDeleteBuffers(1, &EBO);
}

unsigned int Mesh::getMaterialIndex() const noexcept {
  return materialIndex;
}

void Mesh::setMaterialIndex(unsigned int idx) {
  materialIndex = idx;
}

void Mesh::addAttribute(
  GLuint index,
  GLuint size,
  GLenum type,
  GLboolean normalized,
  GLsizei stride,
  const void *pointer
) {
  glVertexAttribPointer(index, size, type, normalized, stride, pointer);
  glEnableVertexAttribArray(index);
}

void Mesh::draw() const {

  glBindVertexArray(VAO);

  glDrawElements(GL_TRIANGLES, indiceCount, GL_UNSIGNED_INT, nullptr);

  glBindVertexArray(0);
}

const vector<Vertex> &Mesh::getVertices() const noexcept {
  return vertices;
}

Mesh::Mesh(Mesh &&other) noexcept
: VAO(other.VAO),
  VBO(other.VBO),
  EBO(other.EBO),
  indiceCount(other.indiceCount),
  vertices(std::move(other.vertices)),
  indices(std::move(other.indices)),
  materialIndex(other.materialIndex) {

  other.VAO = 0;
  other.VBO = 0;
  other.EBO = 0;
  other.indiceCount = 0;
}

Mesh &Mesh::operator=(Mesh &&other) noexcept {
  if (this == &other) {
    return *this;
  }

  glDeleteVertexArrays(1, &VAO);
  glDeleteBuffers(1, &VBO);
  glDeleteBuffers(1, &EBO);

  VAO = other.VAO;
  VBO = other.VBO;
  EBO = other.EBO;
  indiceCount = other.indiceCount;

  vertices = std::move(other.vertices);
  indices = std::move(other.indices);
  materialIndex = other.materialIndex;

  other.VAO = 0;
  other.VBO = 0;
  other.EBO = 0;
  other.indiceCount = 0;

  return *this;
}