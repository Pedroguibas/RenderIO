#include <iostream>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <stdexcept>
#include <vector>
#include <optional>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Vertex.h"
#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "MeshFactory.h"
#include "Texture.h"
#include "Lights.h"
#include "Material.h"
#include "Model.h"
#include "InputHandler.h"
using std::cout;
using std::nullopt;
using std::vector;

void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
  glViewport(0, 0, width, height);
}

int main() {
  const int DEFAULT_INPUTSET = 0;
  const int DEFAULT_MOUSE_INPUTSET = 0;

  if (!glfwInit()) {
    cout << "Failed to initialize GLFW\n";
    return -1;
  }

  glfwWindowHint(GLFW_DEPTH_BITS, 24);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  GLFWwindow *window =
    glfwCreateWindow(1280, 720, "RenderIO", nullptr, nullptr);

  if (!window) {
    cout << "Failed to create window\n";
    return -1;
  }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);
  InputHandler inputs(window, DEFAULT_INPUTSET);
  MouseInputHandler mouseInputs(window, DEFAULT_MOUSE_INPUTSET);

  if (!gladLoadGL(glfwGetProcAddress)) {
    cout << "Failed to load GLAD\n";
    return -1;
  }

  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);

  int fb_width, fb_height;
  glfwGetFramebufferSize(window, &fb_width, &fb_height);
  glViewport(0, 0, fb_width, fb_height);
  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

  glClearColor(0.5f, 0.7f, 1.0f, 1.0f);

  Shader *shader, *skinninglessShader;
  try {
    shader = Shader::create(
      "shaders/basicPbr.vert",
      "shaders/basicPbr.frag",
      {"HAS_UV", "HAS_NORMAL", "HAS_SKINNING"}
    );

    skinninglessShader = Shader::create(
      "shaders/basicPbr.vert", "shaders/basicPbr.frag", {"HAS_UV", "HAS_NORMAL"}
    );
  } catch (const std::exception &e) {
    cout << e.what();
    return -1;
  }

  Camera cam({0.0f, 3.0f, 4.0f});
  shader->use();

  std::shared_ptr<Texture> groundTex;
  std::shared_ptr<Texture> boxDiffuse;
  std::shared_ptr<Texture> boxSpecular;
  std::shared_ptr<Texture> lampDiffuse;
  std::shared_ptr<Texture> lampSpecular;
  std::shared_ptr<Texture> lampEmission;
  try {
    groundTex = std::make_shared<Texture>("textures/ground.jpg");

    boxDiffuse = std::make_shared<Texture>("textures/box_diffuse.png");

    boxSpecular = std::make_shared<Texture>("textures/box_specular.png");

    lampDiffuse = std::make_shared<Texture>("textures/lamp_diffuse.png");

    lampSpecular = std::make_shared<Texture>("textures/lamp_specular.png");

    lampEmission = std::make_shared<Texture>("textures/lamp_emission.png");
  } catch (const std::exception &e) {
    cout << e.what();
    return -1;
  }

  DirectionLight light(vec4(1.0f), vec3(-1.0f, -1.0f, -1.0f));
  PointLight pLight(
    vec4(1.0f, 1.0f, 0.0f, 1.0f), vec3(1.0f, 0.5f, 0.0f), {.constant = 0.7f}
  );
  SpotLight sLight(
    vec4(0.2f, 0.5f, 0.8f, 1.0f),
    vec3(3.0f, 3.0f, 0.0f),
    glm::normalize(vec3(-1.0f, -1.0f, 0.0f))
  );

  Material box = Material::createPhong(
    {.albedo = {.texture = boxDiffuse, .mapEnabled = true},
     .specular = {.texture = boxSpecular, .enabled = true, .mapEnabled = true},
     .emission = {.enabled = false}}
  );
  Material ground = Material::createPhong(
    {.albedo = {.texture = groundTex}, .specular = {.enabled = true}}
  );
  Material pbrGround = Material::createPBR(
    {.albedo = {.texture = groundTex, .mapEnabled = true},
     .metallic = {.value = 0.5f},
     .ao = {.value = 0.5}}
  );
  Material lampMaterial = Material::createPhong({
    .albedo = {.texture = lampDiffuse, .mapEnabled = true},
    .specular = {.texture = lampSpecular, .enabled = true, .mapEnabled = true},
    .emission = {.texture = lampEmission, .enabled = true, .mapEnabled = true},
  });

  MeshFactory mf;

  Mesh cube = mf.box().withUv().withNormals().build();
  Mesh lamp = mf.box().withUv().withNormals().build();
  Mesh floor(
    {Vertex(
       vec3{-15.0f, 0.0f, 15.0f},
       nullopt,
       glm::vec2{0.0f, 0.0f},
       vec3{0.0f, 1.0f, 0.0f}
     ),
     Vertex(
       vec3{15.0f, 0.0f, 15.0f},
       nullopt,
       glm::vec2{5.0f, 0.0f},
       vec3{0.0f, 1.0f, 0.0f}
     ),
     Vertex(
       vec3{-15.0f, 0.0f, -15.0f},
       nullopt,
       glm::vec2{0.0f, 5.0f},
       vec3{0.0f, 1.0f, 0.0f}
     ),
     Vertex(
       vec3{15.0f, 0.0f, -15.0f},
       nullopt,
       glm::vec2{5.0f, 5.0f},
       vec3{0.0f, 1.0f, 0.0f}
     )},
    {0, 1, 2, 2, 1, 3}
  );

  Model miku("models/miku_v6/source/miku.gltf");
  // Model miku("models/cyberpunk_character/scene.gltf");
  // miku.scale(glm::vec3{-3.0});
  // miku.rotateX(glm::radians(270.0f));
  auto bounds = miku.getBounds();
  float halfHeight = (bounds.max.x - bounds.min.x) * 0.5f;

  miku.translate(
    glm::vec3{0.0f, halfHeight * miku.getTransform().scale.x, 0.0f}
  );

  auto &node = miku.getNode("j_ude_l_wj_07");

  float deltaTime = glfwGetTime();

  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_SPACE, [&]() {
    cam.moveUp(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_LEFT_SHIFT, [&]() {
    cam.moveDown(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_W, [&]() {
    cam.moveForward(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_A, [&]() {
    cam.moveLeft(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_S, [&]() {
    cam.moveBackwards(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Hold, GLFW_KEY_D, [&]() {
    cam.moveRight(deltaTime);
  });
  inputs.listen(ButtonEventEnum::Press, GLFW_KEY_ESCAPE, [&]() {
    mouseInputs.showCursor();
  });
  mouseInputs.setCursorAction([&](float x, float y) {
    static float previousX = 0.0f, previousY = 0.0f;

    cam.rotate(x - previousX, y - previousY);

    previousX = x;
    previousY = y;
  });
  mouseInputs.hideCursor();

  float lastTick = glfwGetTime();
  float rotation = 0;
  bool foldingArm = true;
  float foldingSpeed = 1;
  int w_width, w_height;
  while (!glfwWindowShouldClose(window)) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    float currentTick = glfwGetTime();
    deltaTime = currentTick - lastTick;
    lastTick = currentTick;

    if (foldingArm) {
      rotation -= foldingSpeed;
      node.rotateZ(glm::radians(-foldingSpeed));
      if (rotation <= -90)
        foldingArm = false;
    } else {
      rotation += foldingSpeed;
      node.rotateZ(glm::radians(foldingSpeed));
      if (rotation >= 0)
        foldingArm = true;
    }

    glfwPollEvents();
    inputs.handleInputs();
    mouseInputs.handleInputs();
    glfwGetWindowSize(window, &w_width, &w_height);

    glm::mat4 model(1.0f);
    mat4 view = cam.getView();
    mat4 perspective = cam.getPerspective((float)w_width / (float)w_height);

    skinninglessShader->use();
    skinninglessShader->setMat4("model", model);
    skinninglessShader->setMat4("view", view);
    skinninglessShader->setMat4("perspective", perspective);
    skinninglessShader->setFloat("ambientStrength", 0.25f);
    skinninglessShader->setVec3("cameraPos", cam.getPosition());
    light.upload(*skinninglessShader, "light");
    pLight.upload(*skinninglessShader, "pLight");
    sLight.upload(*skinninglessShader, "sLight");
    pbrGround.use(*skinninglessShader);
    floor.draw();

    // model = glm::translate(glm::mat4(1.0f), {-1.0f, 0.5f, 0.0f});
    // shader->setMat4("model", model);
    // cube.draw(*shader);

    // model = glm::translate(glm::mat4(1.0f), {1.0f, 0.5f, 0.0f});
    // shader->setMat4("model", model);
    // lamp.draw(*shader);

    // shader->setMat4("model", model);
    shader->use();
    shader->setMat4("view", view);
    shader->setMat4("perspective", perspective);
    shader->setFloat("ambientStrength", 0.25f);
    shader->setVec3("cameraPos", cam.getPosition());
    light.upload(*shader, "light");
    pLight.upload(*shader, "pLight");
    sLight.upload(*shader, "sLight");
    miku.draw(*shader);

    glfwSwapBuffers(window);
  }

  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}