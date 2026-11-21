#pragma once

#include <etna/Buffer.hpp>
#include <etna/ComputePipeline.hpp>
#include <etna/GraphicsPipeline.hpp>
#include <etna/Image.hpp>
#include <etna/Sampler.hpp>
#include <glm/glm.hpp>
#include <gui/ImGuiRenderer.hpp>

#include "GenerationParams.hpp"

#include "scene/SceneManager.hpp"
#include "wsi/Keyboard.hpp"

#include "FramePacket.hpp"
#include "Textures.hpp"
#include "Rocks.hpp"

class WorldRenderer
{
public:
  WorldRenderer();

  void loadScene(std::filesystem::path path);

  void loadShaders();
  void allocateResources(glm::uvec2 swapchain_resolution);
  void setupPipelines(vk::Format swapchain_format);

  void debugInput(const Keyboard& kb);
  void update(const FramePacket& packet);
  void drawGui();
  void renderWorld(
    vk::CommandBuffer cmd_buf, vk::Image target_image, vk::ImageView target_image_view);

private:
  void renderScene(
    vk::CommandBuffer cmd_buf, const glm::mat4x4& glob_tm, vk::PipelineLayout pipeline_layout);
  void loadTextures();

private:
  std::unique_ptr<SceneManager> sceneMgr;

  etna::Buffer constants;

  struct PushConstants
  {
    glm::mat4x4 projView;
    glm::mat4x4 model;
  } pushConst2M;

  Rocks rocks;
  etna::Image depth;

  glm::mat4x4 worldViewProj;
  glm::mat4x4 lightMatrix;

  glm::uvec2 resolution;

  const glm::uvec2 heightMapResolution = {1024, 1024};
  const glm::uvec2 triangleGridResolution = {256, 256};
  const glm::uvec2 localSize = {32, 32};

  etna::Image heightMap;
  etna::ComputePipeline generateHeightMapPipeline;
  etna::GraphicsPipeline terrainPipeline;
  etna::Sampler sampler{};
  etna::Sampler terrainSampler{etna::Sampler::CreateInfo{
    .addressMode = vk::SamplerAddressMode::eRepeat,
    .name = "heightmap_sampler",
  }};
  GenerationParams genParams{.x = 0.f, .y = 0.f, .r = 0.4f, .bank_width = 0.6f};
  bool heightMapNeedsRegeneration = true;

  Textures sandTextures;
  Textures grassTextures;
  Textures rockTextures;
  Textures snowTextures;

  glm::vec3 lightPos = {0.f, 3.f, 0.f};
  float lightColor[3] = {1.f, 1.f, 1.f};
  glm::vec3 eye{};

  float materialMipLevel = 0.f;
  float rockDensity = 0.5f;
  float rockDrawDistance = 20.f;
  float rockMinSize = 0.045f;
  float rockMaxSize = 0.16f;
};
