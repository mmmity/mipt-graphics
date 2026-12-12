#pragma once

#include <etna/Buffer.hpp>
#include <etna/ComputePipeline.hpp>
#include <etna/GraphicsPipeline.hpp>
#include <etna/Image.hpp>
#include <etna/Sampler.hpp>
#include <glm/glm.hpp>
#include <vector>

class Grass
{
public:
  void loadGeometry();
  void setupPipeline(const std::vector<vk::Format>& color_formats, vk::Format depth_format);
  void generateInstances(
    vk::CommandBuffer cmd_buf,
    etna::Image& heightmap,
    vk::Sampler heightmap_sampler,
    glm::uvec2 grid_resolution,
    const glm::mat4& proj_view,
    const glm::vec3& eye,
    float draw_distance,
    float density,
    float height_scale,
    float wind_strength);
  void prepareRender(vk::CommandBuffer cmd_buf);
  struct GrassPushConstants
  {
    glm::mat4 projView;
    glm::vec4 wind;
    float currentTime;
    float tessellationLevel;
    float tessellationDistance;
  };

  void render(vk::CommandBuffer cmd_buf, const GrassPushConstants& pc, bool depth_pass = false);

private:
  struct Instance
  {
    glm::vec4 positionHeight;
    glm::vec4 widthDirection;
    glm::vec4 colorDistance;
  };

  etna::Buffer vertices;
  etna::Buffer instances;
  etna::Buffer drawCommand;
  etna::Image placementMask;
  etna::Sampler placementSampler{etna::Sampler::CreateInfo{
    .addressMode = vk::SamplerAddressMode::eRepeat,
    .name = {},
  }};
  etna::ComputePipeline generatePipeline;
  const glm::uvec2 placementResolution = {256, 256};
  etna::GraphicsPipeline pipeline;
  etna::GraphicsPipeline depthPipeline;
  vk::DescriptorSet descriptorSet;
  vk::DescriptorSet depthDescriptorSet;
  bool uploadNeedsBarrier = true;
};
