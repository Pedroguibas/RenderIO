#pragma once

#include <glm/glm.hpp>
#include <optional>

struct VertexGPU {
    glm::vec3 position;
    glm::vec2 uv;
    glm::vec4 color;
    glm::vec3 normal;
    glm::vec4 tangent;
    glm::ivec4 bones;
    glm::vec4 boneWeights;
};

class Vertex {
  private:
    glm::vec3 position;
    std::optional<glm::vec2> uv;
    std::optional<glm::vec4> color;
    std::optional<glm::vec3> normal;
    std::optional<glm::vec4> tangent;
    std::optional<glm::ivec4> bones;
    std::optional<glm::vec4> boneWeights;

    unsigned int length;

    void updateLength();

  public:
    Vertex(
      const glm::vec3 &position,
      const std::optional<glm::vec4> &color = std::nullopt,
      const std::optional<glm::vec2> &uv = std::nullopt,
      const std::optional<glm::vec3> &normal = std::nullopt,
      const std::optional<glm::vec4> &tangent = std::nullopt,
      const std::optional<glm::ivec4> &bones = std::nullopt,
      const std::optional<glm::vec4> &boneWeights = std::nullopt
    );

    void setPosition(const glm::vec3 &position);
    glm::vec3 getPosition() const;

    void setUv(const std::optional<glm::vec2> &uv);
    std::optional<glm::vec2> getUv() const;

    void setColor(const std::optional<glm::vec4> &color);
    std::optional<glm::vec4> getColor() const;

    void setNormal(const std::optional<glm::vec3> &normal);
    std::optional<glm::vec3> getNormal() const;

    void setTangent(const std::optional<glm::vec4> &tangent);
    std::optional<glm::vec4> getTangent() const;

    void setBones(const std::optional<glm::ivec4> &bones);
    std::optional<glm::ivec4> getBones() const;

    void setBoneWeights(const std::optional<glm::vec4> &weights);
    std::optional<glm::vec4> setBoneWeights() const;

    VertexGPU toGpu() const;

    bool hasColor() const;
    bool hasUv() const;
    bool hasNormal() const;
    bool hasTangent() const;
    bool hasBones() const;

    static glm::vec4 genTangent(
      const glm::vec3 &p1,
      const glm::vec3 &p2,
      const glm::vec3 &p3,
      const glm::vec2 &uv1,
      const glm::vec2 &uv2,
      const glm::vec2 &uv3,
      const glm::vec3 &N
    );
};