#include "Grass.hpp"
#include "Textures.hpp"

#include <etna/BlockingTransferHelper.hpp>
#include <etna/Etna.hpp>
#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>
#include <glm/ext.hpp>

etna::Image load_image(
  const fs::path& path,
  const std::string& name,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr,
  bool is_gs);

void Grass::loadGeometry()
{
  uint32_t segments = 4;
  std::vector<glm::vec2> vertexData;
  std::vector<uint32_t> indexData;
  for (uint32_t i = 0; i < segments; ++i)
  {
    float t = float(i) / float(segments);
    float halfWidth = 0.5f * (1.f - t);
    vertexData.push_back({-halfWidth, t});
    vertexData.push_back({halfWidth, t});
    if (i + 1 < segments)
    {
      uint32_t first = i * 2;
      indexData.insert(
        indexData.end(), {first, first + 1, first + 2, first + 1, first + 3, first + 2});
    }
  }
  vertexData.push_back({0.f, 1.f});
  indexData.insert(indexData.end(), {segments * 2 - 2, segments * 2 - 1, segments * 2});
  indexCount = static_cast<uint32_t>(indexData.size());

  auto& context = etna::get_context();
  auto cmdMgr = context.createOneShotCmdMgr();
  etna::BlockingTransferHelper uploader({.stagingSize = 1024 * 1024});
  vertices = context.createBuffer(etna::Buffer::CreateInfo{
    .size = vertexData.size() * sizeof(glm::vec2),
    .bufferUsage = vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "grass_vertices",
  });
  indices = context.createBuffer(etna::Buffer::CreateInfo{
    .size = indexData.size() * sizeof(uint32_t),
    .bufferUsage = vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "grass_indices",
  });
  instances = context.createBuffer(etna::Buffer::CreateInfo{
    .size = placementResolution.x * placementResolution.y * sizeof(Instance),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer,
    .name = "grass_instances",
  });
  drawCommand = context.createBuffer(etna::Buffer::CreateInfo{
    .size = sizeof(vk::DrawIndexedIndirectCommand),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer |
      vk::BufferUsageFlagBits::eIndirectBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "grass_draw_command",
  });
  uploader.uploadBuffer<glm::vec2>(*cmdMgr, vertices, 0, vertexData);
  uploader.uploadBuffer<uint32_t>(*cmdMgr, indices, 0, indexData);
  // https://polyhaven.com/a/sparse_grass
  placementMask = load_image(
    fs::path(MATERIALS_DIR) / "grass/sparse_grass_mask_1k.png",
    "grass_mask",
    uploader,
    *cmdMgr,
    true);
  uploadNeedsBarrier = true;
}

void Grass::setupPipeline(const std::vector<vk::Format>& color_formats, vk::Format depth_format)
{
  etna::create_program(
    "grass", {GRASS_SHADERS_ROOT "grass.vert.spv", GRASS_SHADERS_ROOT "grass.frag.spv"});
  etna::create_program("grass_depth", {GRASS_SHADERS_ROOT "grass.vert.spv"});
  etna::create_program("generate_grass", {GRASS_SHADERS_ROOT "grass.comp.spv"});

  etna::VertexShaderInputDescription vertexInput{
    .bindings = {etna::VertexShaderInputDescription::Binding{
      .byteStreamDescription =
        {
          .stride = sizeof(glm::vec2),
          .attributes = {{.format = vk::Format::eR32G32Sfloat, .offset = 0}},
        },
    }},
  };
  vk::PipelineRasterizationStateCreateInfo rasterization{
    .polygonMode = vk::PolygonMode::eFill,
    .cullMode = vk::CullModeFlagBits::eNone,
    .frontFace = vk::FrontFace::eCounterClockwise,
    .lineWidth = 1.f,
  };
  auto& pipelineManager = etna::get_context().getPipelineManager();
  generatePipeline =
    pipelineManager.createComputePipeline("generate_grass", etna::ComputePipeline::CreateInfo{});
  pipeline = pipelineManager.createGraphicsPipeline(
    "grass",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = vertexInput,
      .rasterizationConfig = rasterization,
      .blendingConfig =
        {
          .attachments = std::vector<vk::PipelineColorBlendAttachmentState>(
            color_formats.size(),
            vk::PipelineColorBlendAttachmentState{
              .blendEnable = vk::False,
              .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
            }),
          .logicOp = vk::LogicOp::eCopy,
        },
      .depthConfig =
        {
          .depthTestEnable = vk::True,
          .depthWriteEnable = vk::False,
          .depthCompareOp = vk::CompareOp::eEqual,
        },
      .fragmentShaderOutput =
        {
          .colorAttachmentFormats = color_formats,
          .depthAttachmentFormat = depth_format,
        },
    });
  depthPipeline = pipelineManager.createGraphicsPipeline(
    "grass_depth",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = vertexInput,
      .rasterizationConfig = rasterization,
      .blendingConfig = {.attachments = {}, .logicOp = vk::LogicOp::eCopy},
      .fragmentShaderOutput = {.depthAttachmentFormat = depth_format},
    });
}

void Grass::generateInstances(
  vk::CommandBuffer cmd_buf,
  etna::Image& heightmap,
  vk::Sampler heightmap_sampler,
  glm::uvec2 grid_resolution,
  const glm::mat4& proj_view,
  const glm::vec3& eye,
  float draw_distance,
  float density,
  float height_scale,
  float wind_strength)
{
  glm::vec2 cellSize = 10.f / glm::vec2(placementResolution);
  glm::vec2 cameraXZ(eye.x, eye.z);
  glm::ivec2 firstCell = glm::clamp(
    glm::ivec2(glm::floor((cameraXZ - draw_distance + 5.f) / cellSize)),
    glm::ivec2(0),
    glm::ivec2(placementResolution));
  glm::ivec2 lastCell = glm::clamp(
    glm::ivec2(glm::floor((cameraXZ + draw_distance + 5.f) / cellSize)) + 1,
    glm::ivec2(0),
    glm::ivec2(placementResolution));
  glm::uvec2 cellCount(lastCell - firstCell);

  etna::set_state(
    cmd_buf,
    drawCommand.get(),
    vk::PipelineStageFlagBits2::eTransfer,
    vk::AccessFlagBits2::eTransferWrite);
  etna::flush_barriers(cmd_buf);
  vk::DrawIndexedIndirectCommand command{
    .indexCount = indexCount,
    .instanceCount = 0,
    .firstIndex = 0,
    .vertexOffset = 0,
    .firstInstance = 0,
  };
  cmd_buf.updateBuffer(drawCommand.get(), 0, sizeof(command), &command);

  auto program = etna::get_shader_program("generate_grass");
  auto set = etna::create_descriptor_set(
    program.getDescriptorLayoutId(0),
    cmd_buf,
    {etna::Binding{
       0, heightmap.genBinding(heightmap_sampler, vk::ImageLayout::eShaderReadOnlyOptimal)},
     etna::Binding{
       1,
       placementMask.genBinding(placementSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
     etna::Binding{2, instances.genBinding()},
     etna::Binding{3, drawCommand.genBinding()}});
  auto vkSet = set.getVkSet();
  auto layout = generatePipeline.getVkPipelineLayout();
  struct GenerationPushConstants
  {
    glm::mat4 projView;
    glm::vec4 eyeAndDistance;
    glm::ivec2 firstCell;
    glm::uvec2 cellCount;
    glm::uvec2 placementResolution;
    glm::uvec2 gridResolution;
    uint32_t seed;
    float density;
    float heightScale;
    float windStrength;
  } pc{
    proj_view,
    glm::vec4(eye, draw_distance),
    firstCell,
    cellCount,
    placementResolution,
    grid_resolution,
    1000 - 7,
    density,
    height_scale,
    wind_strength,
  };
  cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, generatePipeline.getVkPipeline());
  cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
  cmd_buf.pushConstants<GenerationPushConstants>(layout, vk::ShaderStageFlagBits::eCompute, 0, pc);
  if (cellCount.x > 0 && cellCount.y > 0)
  {
    etna::set_state(
      cmd_buf,
      instances.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderStorageWrite);
    etna::set_state(
      cmd_buf,
      drawCommand.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderStorageRead | vk::AccessFlagBits2::eShaderStorageWrite);
    etna::flush_barriers(cmd_buf);
    cmd_buf.dispatch((cellCount.x + 15) / 16, (cellCount.y + 15) / 16, 1);
  }
  etna::set_state(
    cmd_buf,
    instances.get(),
    vk::PipelineStageFlagBits2::eVertexShader,
    vk::AccessFlagBits2::eShaderStorageRead);
  etna::set_state(
    cmd_buf,
    drawCommand.get(),
    vk::PipelineStageFlagBits2::eDrawIndirect,
    vk::AccessFlagBits2::eIndirectCommandRead);
  etna::flush_barriers(cmd_buf);
}

void Grass::prepareRender(vk::CommandBuffer cmd_buf)
{
  if (uploadNeedsBarrier)
  {
    vk::MemoryBarrier2 barrier{
      .srcStageMask = vk::PipelineStageFlagBits2::eTransfer,
      .srcAccessMask = vk::AccessFlagBits2::eTransferWrite,
      .dstStageMask =
        vk::PipelineStageFlagBits2::eVertexInput | vk::PipelineStageFlagBits2::eVertexShader,
      .dstAccessMask = vk::AccessFlagBits2::eVertexAttributeRead | vk::AccessFlagBits2::eIndexRead,
    };
    cmd_buf.pipelineBarrier2(
      vk::DependencyInfo{.memoryBarrierCount = 1, .pMemoryBarriers = &barrier});
    uploadNeedsBarrier = false;
  }
  auto program = etna::get_shader_program("grass");
  auto set = etna::create_descriptor_set(
    program.getDescriptorLayoutId(0), cmd_buf, {etna::Binding{0, instances.genBinding()}});
  descriptorSet = set.getVkSet();
  auto depthProgram = etna::get_shader_program("grass_depth");
  auto depthSet = etna::create_descriptor_set(
    depthProgram.getDescriptorLayoutId(0), cmd_buf, {etna::Binding{0, instances.genBinding()}});
  depthDescriptorSet = depthSet.getVkSet();
}

void Grass::render(
  vk::CommandBuffer cmd_buf,
  const glm::mat4& proj_view,
  float current_time,
  glm::vec4 wind,
  bool depth_pass)
{
  auto& currentPipeline = depth_pass ? depthPipeline : pipeline;
  auto layout = currentPipeline.getVkPipelineLayout();
  cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, currentPipeline.getVkPipeline());
  auto set = depth_pass ? depthDescriptorSet : descriptorSet;
  cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, 1, &set, 0, nullptr);
  struct GrassPushConstants
  {
    glm::mat4 projView;
    glm::vec4 wind;
    float currentTime;
  } pc{proj_view, wind, current_time};
  cmd_buf.pushConstants<GrassPushConstants>(layout, vk::ShaderStageFlagBits::eVertex, 0, pc);
  cmd_buf.bindVertexBuffers(0, {vertices.get()}, {0});
  cmd_buf.bindIndexBuffer(indices.get(), 0, vk::IndexType::eUint32);
  cmd_buf.drawIndexedIndirect(drawCommand.get(), 0, 1, sizeof(vk::DrawIndexedIndirectCommand));
}
