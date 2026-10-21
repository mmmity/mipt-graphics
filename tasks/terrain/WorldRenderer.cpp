#include "WorldRenderer.hpp"

#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>
#include <etna/Profiling.hpp>
#include <etna/RenderTargetStates.hpp>
#include <glm/ext.hpp>

#include <imgui.h>

WorldRenderer::WorldRenderer() : sceneMgr{std::make_unique<SceneManager>()} {}

void WorldRenderer::allocateResources(glm::uvec2 swapchain_resolution) {
  resolution = swapchain_resolution;

  auto &ctx = etna::get_context();

  heightMap = ctx.createImage(etna::Image::CreateInfo{
      .extent = vk::Extent3D{heightMapResolution.x, heightMapResolution.y, 1},
      .name = "heightmap",
      .format = vk::Format::eR32Sfloat,
      .imageUsage =
          vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eStorage,
  });

  loadTextures();
}

void WorldRenderer::loadTextures() {
  std::filesystem::path materialsDir = MATERIALS_DIR;

  auto &context = etna::get_context();
  auto cmdMgr = context.createOneShotCmdMgr();

  etna::BlockingTransferHelper uploader({.stagingSize = 16ull * 1024 * 1024});

  sandTextures = ::loadTextures(materialsDir / "sand/sand_03_diff_1k.jpg",
                                materialsDir / "sand/sand_03_rough_1k.jpg",
                                materialsDir / "sand/sand_03_disp_1k.jpg",
                                "sand", uploader, *cmdMgr);

  grassTextures =
      ::loadTextures(materialsDir / "grass/grass_ground_diff_1k.jpg",
                     materialsDir / "grass/grass_ground_rough_1k.jpg",
                     materialsDir / "grass/grass_ground_disp_1k.jpg", "grass",
                     uploader, *cmdMgr);

  rockTextures = ::loadTextures(materialsDir / "rock/rock_surface_diff_1k.jpg",
                                materialsDir / "rock/rock_surface_rough_1k.jpg",
                                materialsDir / "rock/rock_surface_disp_1k.jpg",
                                "rock", uploader, *cmdMgr);

  snowTextures = ::loadTextures(materialsDir / "snow/snow_floor_diff_1k.jpg",
                                materialsDir / "snow/snow_floor_rough_1k.jpg",
                                materialsDir / "snow/snow_floor_disp_1k.jpg",
                                "snow", uploader, *cmdMgr);
}

void WorldRenderer::loadScene(std::filesystem::path path) {
  sceneMgr->selectScene(path);
}

void WorldRenderer::loadShaders() {
  etna::create_program("height_map",
                       {TERRAIN_SHADERS_ROOT "heightmap.comp.spv"});
  etna::create_program("terrain", {TERRAIN_SHADERS_ROOT "terrain.vert.spv",
                                   TERRAIN_SHADERS_ROOT "terrain.frag.spv"});
}

void WorldRenderer::setupPipelines(vk::Format swapchain_format) {
  etna::VertexShaderInputDescription sceneVertexInputDesc{
      .bindings = {etna::VertexShaderInputDescription::Binding{
          .byteStreamDescription = sceneMgr->getVertexFormatDescription(),
      }},
  };

  auto &pipelineManager = etna::get_context().getPipelineManager();

  generateHeightMapPipeline = pipelineManager.createComputePipeline(
      "height_map", etna::ComputePipeline::CreateInfo{});

  terrainPipeline = pipelineManager.createGraphicsPipeline(
      "terrain", etna::GraphicsPipeline::CreateInfo{
                     .vertexShaderInput = {},
                     .rasterizationConfig =
                         vk::PipelineRasterizationStateCreateInfo{
                             .polygonMode = vk::PolygonMode::eFill,
                             .cullMode = vk::CullModeFlagBits::eNone,
                             .frontFace = vk::FrontFace::eCounterClockwise,
                             .lineWidth = 1.f,
                         },
                     .fragmentShaderOutput =
                         {
                             .colorAttachmentFormats = {swapchain_format},
                         },
                 });
}

void WorldRenderer::debugInput(const Keyboard &) {}

void WorldRenderer::update(const FramePacket &packet) {
  ZoneScoped;

  // calc camera matrix
  {
    const float aspect = float(resolution.x) / float(resolution.y);
    worldViewProj = packet.mainCam.projTm(aspect) * packet.mainCam.viewTm();

    eye = packet.mainCam.position;
  }
}

void WorldRenderer::renderWorld(vk::CommandBuffer cmd_buf,
                                vk::Image target_image,
                                vk::ImageView target_image_view) {
  ETNA_PROFILE_GPU(cmd_buf, renderWorld);

  // draw final scene to screen
  {
    ETNA_PROFILE_GPU(cmd_buf, renderForward);

    if (heightMapNeedsRegeneration) {
      auto heightmap_info = etna::get_shader_program("height_map");
      auto set = etna::create_descriptor_set(
          heightmap_info.getDescriptorLayoutId(0), cmd_buf,
          {etna::Binding{0, heightMap.genBinding(sampler.get(),
                                                 vk::ImageLayout::eGeneral)}});
      cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute,
                           generateHeightMapPipeline.getVkPipeline());
      auto vkSet = set.getVkSet();
      cmd_buf.bindDescriptorSets(
          vk::PipelineBindPoint::eCompute,
          generateHeightMapPipeline.getVkPipelineLayout(), 0, 1, &vkSet, 0,
          nullptr);

      auto pipelineLayout = generateHeightMapPipeline.getVkPipelineLayout();
      cmd_buf.pushConstants<GenerationParams>(
          pipelineLayout, vk::ShaderStageFlagBits::eCompute, 0, {genParams});
      etna::flush_barriers(cmd_buf);
      cmd_buf.dispatch(heightMapResolution.x / localSize.x,
                       heightMapResolution.y / localSize.y, 1);
      heightMapNeedsRegeneration = false;
    }

    etna::flush_barriers(cmd_buf);

    etna::RenderTargetState renderTargets(
        cmd_buf, {{0, 0}, {resolution.x, resolution.y}},
        {{.image = target_image, .view = target_image_view}}, {});

    auto terrain_program = etna::get_shader_program("terrain");
    auto set = etna::create_descriptor_set(
        terrain_program.getDescriptorLayoutId(0), cmd_buf,
        {etna::Binding{
             0, heightMap.genBinding(terrainSampler.get(),
                                     vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{1, sandTextures.albedo.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{2, sandTextures.roughness.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{3, sandTextures.height.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{4, grassTextures.albedo.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{5, grassTextures.roughness.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{6, grassTextures.height.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{7, rockTextures.albedo.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{8, rockTextures.roughness.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{9, rockTextures.height.genBinding(
                              terrainSampler.get(),
                              vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{10, snowTextures.albedo.genBinding(
                               terrainSampler.get(),
                               vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{11, snowTextures.roughness.genBinding(
                               terrainSampler.get(),
                               vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{12, snowTextures.height.genBinding(
                               terrainSampler.get(),
                               vk::ImageLayout::eShaderReadOnlyOptimal)}});

    auto vkSet = set.getVkSet();

    cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics,
                         terrainPipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,
                               terrainPipeline.getVkPipelineLayout(), 0, 1,
                               &vkSet, 0, nullptr);

    struct PushConstants {
      glm::mat4 mProjView;
      alignas(16) glm::vec3 lightPos;
      alignas(16) glm::vec3 eye;
      alignas(16) glm::vec3 lightColor;
      float materialTiling;
    };
    PushConstants pc{worldViewProj,
                     lightPos,
                     eye,
                     {lightColor[0], lightColor[1], lightColor[2]},
                     materialTiling};
    cmd_buf.pushConstants<PushConstants>(terrainPipeline.getVkPipelineLayout(),
                                         vk::ShaderStageFlagBits::eFragment |
                                             vk::ShaderStageFlagBits::eVertex,
                                         0, pc);

    cmd_buf.draw(triangleGridResolution.x * triangleGridResolution.y * 6, 1, 0,
                 0);
  }
}

void WorldRenderer::drawGui() {
  ImGui::Begin("Simple render settings");
  ImGui::SliderFloat("Island radius", &genParams.r, 0.f, 1.f);
  ImGui::SliderFloat("Bank width", &genParams.bank_width, 0.f, 1.f);
  ImGui::SliderFloat("Island center x", &genParams.x, -1.f, 1.f);
  ImGui::SliderFloat("Island center y", &genParams.y, -1.f, 1.f);

  if (ImGui::Button("Regenerate noise", {200, 20})) {
    heightMapNeedsRegeneration = true;
  }

  ImGui::SliderFloat("Material detail", &materialTiling, 1.f, 50.f);
  ImGui::SliderFloat3("Light color", lightColor, 0.f, 1.f);
  ImGui::SliderFloat("Light X", &lightPos.x, -1.f, 1.f);
  ImGui::SliderFloat("Light Y", &lightPos.y, 1.f, 10.f);
  ImGui::SliderFloat("Light Z", &lightPos.z, -1.f, 1.f);

  ImGui::End();
}