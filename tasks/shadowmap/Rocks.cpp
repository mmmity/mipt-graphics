#include "Rocks.hpp"
#include "Textures.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <tiny_gltf.h>
#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>
#include <glm/ext.hpp>

etna::Image load_image(
  const fs::path& path,
  const std::string& name,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr,
  bool is_gs);

const unsigned char* accessor_data(
  const tinygltf::Model& model, const tinygltf::Accessor& accessor, size_t index)
{
  auto& view = model.bufferViews.at(accessor.bufferView);
  return model.buffers.at(view.buffer).data.data() + view.byteOffset + accessor.byteOffset +
    index * accessor.ByteStride(view);
}

void Rocks::loadModels()
{
  loadModel(boulder, fs::path(MODELS_DIR) / "boulder/boulder_01_1k.gltf");
  loadModel(rock, fs::path(MODELS_DIR) / "rock/rock_09_1k.gltf");
}

void Rocks::loadModel(Model& model, const std::filesystem::path& path)
{
  auto& context = etna::get_context();
  auto cmdMgr = context.createOneShotCmdMgr();
  etna::BlockingTransferHelper uploader({.stagingSize = 16ull * 1024 * 1024});

  tinygltf::TinyGLTF loader;
  tinygltf::Model source;
  std::string error, warning;
  loader.LoadASCIIFromFile(&source, &error, &warning, path.string());

  auto& primitive = source.meshes[0].primitives[0];
  auto& positions = source.accessors.at(primitive.attributes.at("POSITION"));
  auto& normals = source.accessors.at(primitive.attributes.at("NORMAL"));
  auto& uvs = source.accessors.at(primitive.attributes.at("TEXCOORD_0"));

  std::vector<Vertex> vertices(positions.count);
  glm::vec3 minPos(std::numeric_limits<float>::max());
  glm::vec3 maxPos(std::numeric_limits<float>::lowest());
  for (size_t j = 0; j < vertices.size(); ++j)
  {
    auto& vertex = vertices[j];
    std::memcpy(&vertex.position, accessor_data(source, positions, j), sizeof(glm::vec3));
    std::memcpy(&vertex.normal, accessor_data(source, normals, j), sizeof(glm::vec3));
    std::memcpy(&vertex.uv, accessor_data(source, uvs, j), sizeof(glm::vec2));
    minPos = glm::min(minPos, vertex.position);
    maxPos = glm::max(maxPos, vertex.position);
  }

  glm::vec3 extent = maxPos - minPos;
  float size = std::max({extent.x, extent.y, extent.z});
  glm::vec3 origin((minPos.x + maxPos.x) * 0.5f, minPos.y, (minPos.z + maxPos.z) * 0.5f);
  for (auto& vertex : vertices)
  {
    vertex.position = (vertex.position - origin) / size;
  }

  auto& indicesAccessor = source.accessors.at(primitive.indices);
  std::vector<uint32_t> indices(indicesAccessor.count);
  for (size_t j = 0; j < indices.size(); ++j)
  {
    const auto* data = accessor_data(source, indicesAccessor, j);
    switch (indicesAccessor.componentType)
    {
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: {
      uint16_t index;
      std::memcpy(&index, data, sizeof(index));
      indices[j] = index;
      break;
    }
    case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
      std::memcpy(&indices[j], data, sizeof(uint32_t));
      break;
    }
  }

  model.indexCount = static_cast<uint32_t>(indices.size());
  model.vertices = context.createBuffer(etna::Buffer::CreateInfo{
    .size = vertices.size() * sizeof(Vertex),
    .bufferUsage = vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "rock_vertices",
  });
  model.indices = context.createBuffer(etna::Buffer::CreateInfo{
    .size = indices.size() * sizeof(uint32_t),
    .bufferUsage = vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "rock_indices",
  });
  model.instances = context.createBuffer(etna::Buffer::CreateInfo{
    .size = instanceCapacity * sizeof(Instance),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer,
    .name = "rock_instances",
  });
  model.drawCommand = context.createBuffer(etna::Buffer::CreateInfo{
    .size = sizeof(vk::DrawIndexedIndirectCommand),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer |
      vk::BufferUsageFlagBits::eIndirectBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "rock_draw_command",
  });
  uploader.uploadBuffer<Vertex>(*cmdMgr, model.vertices, 0, vertices);
  uploader.uploadBuffer<uint32_t>(*cmdMgr, model.indices, 0, indices);

  auto& material = source.materials.at(primitive.material);
  int texture = material.pbrMetallicRoughness.baseColorTexture.index;
  auto& image = source.images.at(source.textures.at(texture).source);
  model.albedo =
    load_image(path.parent_path() / image.uri, "rock_albedo", uploader, *cmdMgr, false);

  int roughnessTexture = material.pbrMetallicRoughness.metallicRoughnessTexture.index;
  auto& roughnessImage = source.images.at(source.textures.at(roughnessTexture).source);
  model.roughnessMetallic = context.createImage(etna::Image::CreateInfo{
    .extent = {uint32_t(roughnessImage.width), uint32_t(roughnessImage.height), 1},
    .name = "rock_roughness_metallic",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst,
  });
  std::vector<std::byte> pixels(roughnessImage.image.size());
  std::memcpy(pixels.data(), roughnessImage.image.data(), pixels.size());
  uploader.uploadImage(*cmdMgr, model.roughnessMetallic, 0, 0, pixels);
}

void Rocks::setupPipeline(const std::vector<vk::Format>& color_formats, vk::Format depth_format)
{
  etna::create_program(
    "rocks", {SHADOWMAP_SHADERS_ROOT "rocks.vert.spv", SHADOWMAP_SHADERS_ROOT "rocks.frag.spv"});

  etna::create_program("rocks_depth", {SHADOWMAP_SHADERS_ROOT "rocks.vert.spv"});

  etna::create_program("generate_rocks", {SHADOWMAP_SHADERS_ROOT "rocks.comp.spv"});
  generatePipeline = etna::get_context().getPipelineManager().createComputePipeline(
    "generate_rocks", etna::ComputePipeline::CreateInfo{});

  etna::VertexShaderInputDescription vertexInput{
    .bindings = {etna::VertexShaderInputDescription::Binding{
      .byteStreamDescription =
        {
          .stride = sizeof(Vertex),
          .attributes =
            {
              {.format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, position)},
              {.format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, normal)},
              {.format = vk::Format::eR32G32Sfloat, .offset = offsetof(Vertex, uv)},
            },
        },
    }},
  };

  auto& pipelineManager = etna::get_context().getPipelineManager();
  pipeline = pipelineManager.createGraphicsPipeline(
    "rocks",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = vertexInput,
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
    "rocks_depth",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = vertexInput,
      .rasterizationConfig =
        vk::PipelineRasterizationStateCreateInfo{
          .polygonMode = vk::PolygonMode::eFill,
          .cullMode = vk::CullModeFlagBits::eNone,
          .frontFace = vk::FrontFace::eClockwise,
          .depthBiasEnable = vk::True,
          .lineWidth = 1.f,
        },
      .blendingConfig = {.attachments = {}, .logicOp = vk::LogicOp::eCopy},
      .depthConfig =
        {
          .depthTestEnable = vk::True,
          .depthWriteEnable = vk::True,
          .depthCompareOp = vk::CompareOp::eGreaterOrEqual,
        },
      .fragmentShaderOutput = {.depthAttachmentFormat = depth_format},
      .dynamicStates =
        {
          vk::DynamicState::eViewport,
          vk::DynamicState::eScissor,
          vk::DynamicState::eDepthBias,
        },
    });
}

void Rocks::generateInstances(
  vk::CommandBuffer cmd_buf,
  etna::Image& heightmap,
  vk::Sampler heightmap_sampler,
  glm::uvec2 grid_resolution,
  const glm::mat4& proj_view,
  const glm::vec3& eye,
  float density,
  float draw_distance,
  glm::vec2 size_range)
{
  float cellSize = 0.25f;
  float radius = size_range.y * 1.2f * 0.86f;
  glm::vec2 cameraXZ(eye.x, eye.z);
  glm::ivec2 firstCell = glm::clamp(
    glm::ivec2(glm::floor((cameraXZ - draw_distance - radius + 5.f) / cellSize)),
    glm::ivec2(0),
    glm::ivec2(40));
  glm::ivec2 lastCell = glm::clamp(
    glm::ivec2(glm::floor((cameraXZ + draw_distance + radius + 5.f) / cellSize)) + 1,
    glm::ivec2(0),
    glm::ivec2(40));
  glm::uvec2 cellCount(lastCell - firstCell);
  GenerationPushConstants params{
    proj_view,
    glm::vec4(eye, draw_distance),
    glm::vec4(density, size_range.x, size_range.y, cellSize),
    firstCell,
    cellCount,
    grid_resolution,
    1000 - 7,
    cellCount.x * cellCount.y,
  };
  generateModelInstances(boulder, cmd_buf, heightmap, heightmap_sampler, params);
  params.seed = 993 - 7;
  generateModelInstances(rock, cmd_buf, heightmap, heightmap_sampler, params);
}

void Rocks::generateModelInstances(
  Model& model,
  vk::CommandBuffer cmd_buf,
  etna::Image& heightmap,
  vk::Sampler heightmap_sampler,
  const GenerationPushConstants& params)
{
  etna::set_state(
    cmd_buf,
    model.drawCommand.get(),
    vk::PipelineStageFlagBits2::eTransfer,
    vk::AccessFlagBits2::eTransferWrite);
  etna::flush_barriers(cmd_buf);
  vk::DrawIndexedIndirectCommand drawCommand{
    .indexCount = model.indexCount,
    .instanceCount = 0,
    .firstIndex = 0,
    .vertexOffset = 0,
    .firstInstance = 0,
  };
  cmd_buf.updateBuffer(model.drawCommand.get(), 0, sizeof(drawCommand), &drawCommand);

  auto program = etna::get_shader_program("generate_rocks");
  auto set = etna::create_descriptor_set(
    program.getDescriptorLayoutId(0),
    cmd_buf,
    {etna::Binding{
       0, heightmap.genBinding(heightmap_sampler, vk::ImageLayout::eShaderReadOnlyOptimal)},
     etna::Binding{1, model.instances.genBinding()},
     etna::Binding{2, model.drawCommand.genBinding()}});
  auto vkSet = set.getVkSet();
  auto layout = generatePipeline.getVkPipelineLayout();
  cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, generatePipeline.getVkPipeline());
  cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
  cmd_buf.pushConstants<GenerationPushConstants>(
    layout, vk::ShaderStageFlagBits::eCompute, 0, params);
  etna::set_state(
    cmd_buf,
    model.instances.get(),
    vk::PipelineStageFlagBits2::eComputeShader,
    vk::AccessFlagBits2::eShaderStorageWrite);
  etna::set_state(
    cmd_buf,
    model.drawCommand.get(),
    vk::PipelineStageFlagBits2::eComputeShader,
    vk::AccessFlagBits2::eShaderStorageRead | vk::AccessFlagBits2::eShaderStorageWrite);
  etna::flush_barriers(cmd_buf);
  if (params.instanceCount > 0)
  {
    cmd_buf.dispatch((params.instanceCount + 63) / 64, 1, 1);
  }
  etna::set_state(
    cmd_buf,
    model.instances.get(),
    vk::PipelineStageFlagBits2::eVertexShader,
    vk::AccessFlagBits2::eShaderStorageRead);
  etna::set_state(
    cmd_buf,
    model.drawCommand.get(),
    vk::PipelineStageFlagBits2::eDrawIndirect,
    vk::AccessFlagBits2::eIndirectCommandRead);
  etna::flush_barriers(cmd_buf);
}

void Rocks::prepareRender(vk::CommandBuffer cmd_buf)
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

  prepareModel(boulder, cmd_buf);
  prepareModel(rock, cmd_buf);
}

void Rocks::prepareModel(Model& model, vk::CommandBuffer cmd_buf)
{
  auto program = etna::get_shader_program("rocks");
  auto set = etna::create_descriptor_set(
    program.getDescriptorLayoutId(0),
    cmd_buf,
    {etna::Binding{0, model.instances.genBinding()},
     etna::Binding{
       1, model.albedo.genBinding(sampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
     etna::Binding{
       2,
       model.roughnessMetallic.genBinding(
         sampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
  model.descriptorSet = set.getVkSet();
  auto depthProgram = etna::get_shader_program("rocks_depth");
  auto depthSet = etna::create_descriptor_set(
    depthProgram.getDescriptorLayoutId(0),
    cmd_buf,
    {etna::Binding{0, model.instances.genBinding()}});
  model.depthDescriptorSet = depthSet.getVkSet();
}

void Rocks::render(vk::CommandBuffer cmd_buf, const glm::mat4& proj_view, bool depth_pass)
{
  auto& currentPipeline = depth_pass ? depthPipeline : pipeline;
  auto layout = currentPipeline.getVkPipelineLayout();
  cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, currentPipeline.getVkPipeline());
  cmd_buf.pushConstants<glm::mat4>(layout, vk::ShaderStageFlagBits::eVertex, 0, proj_view);
  renderModel(boulder, cmd_buf, layout, depth_pass);
  renderModel(rock, cmd_buf, layout, depth_pass);
}

void Rocks::renderModel(
  Model& model, vk::CommandBuffer cmd_buf, vk::PipelineLayout layout, bool depth_pass)
{
  auto set = depth_pass ? model.depthDescriptorSet : model.descriptorSet;
  cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, 1, &set, 0, nullptr);
  cmd_buf.bindVertexBuffers(0, {model.vertices.get()}, {0});
  cmd_buf.bindIndexBuffer(model.indices.get(), 0, vk::IndexType::eUint32);
  cmd_buf.drawIndexedIndirect(
    model.drawCommand.get(), 0, 1, sizeof(vk::DrawIndexedIndirectCommand));
}
