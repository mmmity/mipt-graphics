#pragma once

#include <filesystem>
#include <vector>
#include <etna/ComputePipeline.hpp>
#include <etna/Buffer.hpp>
#include <etna/Image.hpp>
#include <etna/GraphicsPipeline.hpp>
#include <etna/Sampler.hpp>
#include <glm/glm.hpp>

class Rocks
{
public:
  void loadModels();
  void setupPipeline(const std::vector<vk::Format>& color_formats, vk::Format depth_format);
  void generateInstances(
    vk::CommandBuffer cmd_buf,
    etna::Image& heightmap,
    vk::Sampler heightmap_sampler,
    glm::uvec2 grid_resolution,
    const glm::mat4& proj_view,
    const glm::vec3& eye,
    float density,
    float draw_distance,
    glm::vec2 size_range);
  void prepareRender(vk::CommandBuffer cmd_buf);
  void render(vk::CommandBuffer cmd_buf, const glm::mat4& proj_view, bool depth_pass = false);

private:
  struct Vertex
  {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
  };

  struct Instance
  {
    glm::mat4 model;
    glm::vec4 color;
  };

  struct Model
  {
    etna::Buffer vertices;
    etna::Buffer indices;
    etna::Buffer instances;
    etna::Image albedo;
    etna::Image roughnessMetallic;
    uint32_t indexCount = 0;
    etna::Buffer drawCommand;
    vk::DescriptorSet descriptorSet;
    vk::DescriptorSet depthDescriptorSet;
  };

  struct GenerationPushConstants
  {
    glm::mat4 projView;
    glm::vec4 eyeAndDistance;
    glm::vec4 densitySizeCell;
    glm::ivec2 firstCell;
    glm::uvec2 cellCount;
    glm::uvec2 gridResolution;
    uint32_t seed;
    uint32_t instanceCount;
  };

  void loadModel(Model& model, const std::filesystem::path& path);
  void generateModelInstances(
    Model& model,
    vk::CommandBuffer cmd_buf,
    etna::Image& heightmap,
    vk::Sampler heightmap_sampler,
    const GenerationPushConstants& params);
  void prepareModel(Model& model, vk::CommandBuffer cmd_buf);
  void renderModel(
    Model& model, vk::CommandBuffer cmd_buf, vk::PipelineLayout layout, bool depth_pass);

  Model boulder;
  Model rock;
  etna::GraphicsPipeline pipeline;
  etna::GraphicsPipeline depthPipeline;
  etna::ComputePipeline generatePipeline;
  uint32_t instanceCapacity = 1600;
  etna::Sampler sampler{etna::Sampler::CreateInfo{
    .addressMode = vk::SamplerAddressMode::eRepeat,
    .name = "rocks_sampler",
  }};
  bool uploadNeedsBarrier = true;
};
