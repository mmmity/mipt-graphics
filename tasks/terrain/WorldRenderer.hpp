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

class WorldRenderer {
public:
  WorldRenderer();

  void loadScene(std::filesystem::path path);

  void loadShaders();
  void allocateResources(glm::uvec2 swapchain_resolution);
  void setupPipelines(vk::Format swapchain_format);

  void debugInput(const Keyboard &kb);
  void update(const FramePacket &packet);
  void drawGui();
  void renderWorld(vk::CommandBuffer cmd_buf, vk::Image target_image,
                   vk::ImageView target_image_view);

private:
  void renderScene(vk::CommandBuffer cmd_buf, const glm::mat4x4 &glob_tm,
                   vk::PipelineLayout pipeline_layout);
  void loadTextures();

private:
  std::unique_ptr<SceneManager> sceneMgr;

  etna::Buffer constants;

  struct PushConstants {
    glm::mat4x4 projView;
    glm::mat4x4 model;
  } pushConst2M;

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
  GenerationParams genParams{.x = 0, .y = 0, .r = 0.4, .bank_width = 0.6};
  bool heightMapNeedsRegeneration = true;

  Textures sandTextures;
  Textures grassTextures;
  Textures rockTextures;
  Textures snowTextures;

  glm::vec3 lightPos = {0.0, 3.0, 0.0};
  float lightColor[3] = {1.0, 1.0, 1.0};
  glm::vec3 eye{};

  float materialTiling = 1.f;
};
