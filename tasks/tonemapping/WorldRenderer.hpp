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
  etna::Image hdrImage;
  etna::Sampler copySampler{etna::Sampler::CreateInfo{}};
  etna::GraphicsPipeline copyPipeline;
  etna::Image colorLut;
  bool colorCorrectionEnabled = true;
  etna::Buffer luminanceStats;
  etna::Buffer exposure;
  etna::ComputePipeline luminancePipeline;
  etna::ComputePipeline histogramPipeline;
  etna::ComputePipeline exposurePipeline;
  bool exposureNeedsInitialization = true;
  bool tonemappingEnabled = true;
  float previousTime = 0.f;
  float deltaTime = 0.f;
  etna::Image gBufferAlbedo;
  etna::Image gBufferNormal;
  etna::Image decalAlbedo;
  etna::Image decalNormal;
  etna::GraphicsPipeline terrainDepthPipeline;
  etna::GraphicsPipeline deferredPipeline;
  etna::GraphicsPipeline decalPipeline;

  glm::mat4x4 worldViewProj;
  glm::mat4x4 lightMatrix;

  glm::uvec2 resolution;

  const glm::uvec2 heightMapResolution = {1024, 1024};
  const glm::uvec2 triangleGridResolution = {256, 256};
  const glm::uvec2 localSize = {32, 32};

  etna::Image skyMap;
  etna::Sampler skySampler{etna::Sampler::CreateInfo{}};
  etna::ComputePipeline generateSkyMapPipeline;
  etna::Image cloudNoise;
  etna::ComputePipeline generateCloudNoisePipeline;
  const uint32_t cloudNoiseResolution = 128;
  etna::Sampler cloudSampler{etna::Sampler::CreateInfo{
    .addressMode = vk::SamplerAddressMode::eRepeat,
    .name = {},
  }};
  const glm::uvec2 skyMapResolution = {2048, 2048};
  glm::vec3 sunDir = {0.4f, 0.8f, 0.2f};
  float sunAzimuth = glm::degrees(glm::atan(sunDir.z, sunDir.x));
  float sunElevation = glm::degrees(glm::asin(glm::normalize(sunDir).y));
  glm::vec3 sunColor = {1.f, 0.9f, 0.7f};
  float sunIntensity = 10.f;
  float cloudCoverage = 0.6f;
  float cloudDensity = 0.25f;
  float cloudScale = 0.01f;
  float cloudMinHeight = 80.f;
  float cloudMaxHeight = 120.f;
  float cloudMaxDistance = 1000.f;
  int cloudSteps = 32;
  int cloudShadowSteps = 4;
  bool skyMapNeedsRegeneration = true;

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

  struct Decal
  {
    glm::vec3 position;
    glm::vec3 size;
    float rotation;
    Textures* textures;
  };

  std::vector<Decal> decals{
    {{-1.2f, 0.5f, 1.f}, {2.f, 2.f, 2.f}, 0.f, &rockTextures},
    {{1.f, 0.5f, 1.3f}, {1.8f, 2.f, 1.8f}, 0.5f, &snowTextures},
    {{0.1f, 0.5f, -1.3f}, {2.4f, 2.f, 1.6f}, -0.35f, &grassTextures},
  };
  float decalOpacity = 0.8f;
  float decalColorStrength = 1.f;
  float decalNormalStrength = 0.35f;
  float decalRoughnessStrength = 1.f;

  glm::vec3 lightPos = {0.f, 3.f, 0.f};
  float lightColor[3] = {1.f, 1.f, 1.f};
  glm::vec3 eye{};

  float materialMipLevel = 0.f;
  float rockDensity = 0.5f;
  float rockDrawDistance = 20.f;
  float rockMinSize = 0.045f;
  float rockMaxSize = 0.16f;
};
