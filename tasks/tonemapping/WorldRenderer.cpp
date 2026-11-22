#include "WorldRenderer.hpp"

#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>
#include <etna/Profiling.hpp>
#include <etna/RenderTargetStates.hpp>
#include <glm/ext.hpp>

#include <imgui.h>
#include <limits>

WorldRenderer::WorldRenderer()
  : sceneMgr{std::make_unique<SceneManager>()}
{
}

void WorldRenderer::allocateResources(glm::uvec2 swapchain_resolution)
{
  resolution = swapchain_resolution;

  auto& ctx = etna::get_context();

  heightMap = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{heightMapResolution.x, heightMapResolution.y, 1},
    .name = "heightmap",
    .format = vk::Format::eR32Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eStorage,
  });

  skyMap = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{skyMapResolution.x, skyMapResolution.y, 1},
    .name = "sky_map",
    .format = vk::Format::eR16G16B16A16Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eStorage | vk::ImageUsageFlagBits::eSampled,
    .layers = 6,
    .flags = vk::ImageCreateFlagBits::eCubeCompatible,
  });
  cloudNoise = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{cloudNoiseResolution, cloudNoiseResolution, cloudNoiseResolution},
    .name = "cloud_noise",
    .format = vk::Format::eR32Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eStorage | vk::ImageUsageFlagBits::eSampled,
    .type = vk::ImageType::e3D,
  });
  skyMapNeedsRegeneration = true;

  depth = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "depth",
    .format = vk::Format::eD32Sfloat,
    .imageUsage =
      vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  hdrImage = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "hdr_image",
    .format = vk::Format::eB10G11R11UfloatPack32,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  luminanceStats = ctx.createBuffer(etna::Buffer::CreateInfo{
    .size = (2 + 100) * sizeof(uint32_t),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "luminance_stats",
  });
  exposure = ctx.createBuffer(etna::Buffer::CreateInfo{
    .size = sizeof(float),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "exposure",
  });
  exposureNeedsInitialization = true;

  gBufferAlbedo = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "gbuffer_albedo",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });
  gBufferNormal = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "gbuffer_normal",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });
  decalAlbedo = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "decal_albedo",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });
  decalNormal = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "decal_normal",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });
  constants = ctx.createBuffer(etna::Buffer::CreateInfo{
    .size = sizeof(glm::mat4) + 3 * sizeof(glm::vec4),
    .bufferUsage = vk::BufferUsageFlagBits::eUniformBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "lighting_constants",
  });

  loadTextures();
  rocks.loadModels();
}

void WorldRenderer::loadTextures()
{
  std::filesystem::path materialsDir = MATERIALS_DIR;

  auto& context = etna::get_context();
  auto cmdMgr = context.createOneShotCmdMgr();

  etna::BlockingTransferHelper uploader({.stagingSize = 16ull * 1024 * 1024});

  colorLut = load_color_lut(
    COLOR_CORRECTION_DIR "/no_correction.png",
    COLOR_CORRECTION_DIR "/with_correction.png",
    uploader,
    *cmdMgr);

  sandTextures = load_textures(
    materialsDir / "sand/sand_03_diff_1k.jpg",
    materialsDir / "sand/sand_03_rough_1k.jpg",
    materialsDir / "sand/sand_03_disp_1k.jpg",
    "sand",
    uploader,
    *cmdMgr);

  grassTextures = load_textures(
    materialsDir / "grass/grass_ground_diff_1k.jpg",
    materialsDir / "grass/grass_ground_rough_1k.jpg",
    materialsDir / "grass/grass_ground_disp_1k.jpg",
    "grass",
    uploader,
    *cmdMgr);

  rockTextures = load_textures(
    materialsDir / "rock/rock_surface_diff_1k.jpg",
    materialsDir / "rock/rock_surface_rough_1k.jpg",
    materialsDir / "rock/rock_surface_disp_1k.jpg",
    "rock",
    uploader,
    *cmdMgr);

  snowTextures = load_textures(
    materialsDir / "snow/snow_floor_diff_1k.jpg",
    materialsDir / "snow/snow_floor_rough_1k.jpg",
    materialsDir / "snow/snow_floor_disp_1k.jpg",
    "snow",
    uploader,
    *cmdMgr);
}

void WorldRenderer::loadScene(std::filesystem::path path)
{
  sceneMgr->selectScene(path);
}

void WorldRenderer::loadShaders()
{
  etna::create_program("luminance", {TONEMAPPING_SHADERS_ROOT "luminance.comp.spv"});
  etna::create_program("histogram", {TONEMAPPING_SHADERS_ROOT "histogram.comp.spv"});
  etna::create_program("exposure", {TONEMAPPING_SHADERS_ROOT "exposure.comp.spv"});
  etna::create_program("height_map", {TONEMAPPING_SHADERS_ROOT "heightmap.comp.spv"});
  etna::create_program("sky_map", {TONEMAPPING_SHADERS_ROOT "skybox.comp.spv"});
  etna::create_program("cloud_noise", {TONEMAPPING_SHADERS_ROOT "cloud_noise.comp.spv"});
  etna::create_program(
    "terrain",
    {TONEMAPPING_SHADERS_ROOT "terrain.vert.spv", TONEMAPPING_SHADERS_ROOT "terrain.frag.spv"});
  etna::create_program("terrain_depth", {TONEMAPPING_SHADERS_ROOT "terrain.vert.spv"});
  etna::create_program(
    "deferred",
    {TONEMAPPING_SHADERS_ROOT "deferred.vert.spv", TONEMAPPING_SHADERS_ROOT "deferred.frag.spv"});
  etna::create_program(
    "decals",
    {TONEMAPPING_SHADERS_ROOT "deferred.vert.spv", TONEMAPPING_SHADERS_ROOT "decals.frag.spv"});
  etna::create_program(
    "copy",
    {TONEMAPPING_SHADERS_ROOT "deferred.vert.spv", TONEMAPPING_SHADERS_ROOT "copy.frag.spv"});
}

void WorldRenderer::setupPipelines(vk::Format swapchain_format)
{
  auto& pipelineManager = etna::get_context().getPipelineManager();

  luminancePipeline =
    pipelineManager.createComputePipeline("luminance", etna::ComputePipeline::CreateInfo{});
  histogramPipeline =
    pipelineManager.createComputePipeline("histogram", etna::ComputePipeline::CreateInfo{});
  exposurePipeline =
    pipelineManager.createComputePipeline("exposure", etna::ComputePipeline::CreateInfo{});

  generateHeightMapPipeline =
    pipelineManager.createComputePipeline("height_map", etna::ComputePipeline::CreateInfo{});

  generateSkyMapPipeline =
    pipelineManager.createComputePipeline("sky_map", etna::ComputePipeline::CreateInfo{});
  generateCloudNoisePipeline =
    pipelineManager.createComputePipeline("cloud_noise", etna::ComputePipeline::CreateInfo{});

  std::vector<vk::Format> colorFormats{gBufferAlbedo.getFormat(), gBufferNormal.getFormat()};
  terrainPipeline = pipelineManager.createGraphicsPipeline(
    "terrain",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = {},
      .rasterizationConfig =
        vk::PipelineRasterizationStateCreateInfo{
          .polygonMode = vk::PolygonMode::eFill,
          .cullMode = vk::CullModeFlagBits::eNone,
          .frontFace = vk::FrontFace::eCounterClockwise,
          .lineWidth = 1.f,
        },
      .blendingConfig =
        {
          .attachments = std::vector<vk::PipelineColorBlendAttachmentState>(
            colorFormats.size(),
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
          .colorAttachmentFormats = colorFormats,
          .depthAttachmentFormat = depth.getFormat(),
        },
    });

  terrainDepthPipeline = pipelineManager.createGraphicsPipeline(
    "terrain_depth",
    etna::GraphicsPipeline::CreateInfo{
      .vertexShaderInput = {},
      .rasterizationConfig =
        vk::PipelineRasterizationStateCreateInfo{
          .polygonMode = vk::PolygonMode::eFill,
          .cullMode = vk::CullModeFlagBits::eNone,
          .frontFace = vk::FrontFace::eCounterClockwise,
          .lineWidth = 1.f,
        },
      .blendingConfig = {.attachments = {}, .logicOp = vk::LogicOp::eCopy},
      .fragmentShaderOutput = {.depthAttachmentFormat = depth.getFormat()},
    });
  rocks.setupPipeline(colorFormats, depth.getFormat());

  decalPipeline = pipelineManager.createGraphicsPipeline(
    "decals",
    etna::GraphicsPipeline::CreateInfo{
      .blendingConfig =
        {
          .attachments = std::vector<vk::PipelineColorBlendAttachmentState>(
            colorFormats.size(),
            vk::PipelineColorBlendAttachmentState{
              .blendEnable = vk::False,
              .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA,
            }),
          .logicOp = vk::LogicOp::eCopy,
        },
      .depthConfig = {},
      .fragmentShaderOutput = {.colorAttachmentFormats = colorFormats},
    });

  deferredPipeline = pipelineManager.createGraphicsPipeline(
    "deferred",
    etna::GraphicsPipeline::CreateInfo{
      .depthConfig = {},
      .fragmentShaderOutput = {.colorAttachmentFormats = {hdrImage.getFormat()}},
    });

  copyPipeline = pipelineManager.createGraphicsPipeline(
    "copy",
    etna::GraphicsPipeline::CreateInfo{
      .depthConfig = {},
      .fragmentShaderOutput = {.colorAttachmentFormats = {swapchain_format}},
    });
}

void WorldRenderer::debugInput(const Keyboard&) {}

void WorldRenderer::update(const FramePacket& packet)
{
  ZoneScoped;

  // calc camera matrix
  {
    const float aspect = float(resolution.x) / float(resolution.y);
    worldViewProj = packet.mainCam.projTm(aspect) * packet.mainCam.viewTm();

    eye = packet.mainCam.position;
  }
  deltaTime = glm::max(packet.currentTime - previousTime, 0.f);
  previousTime = packet.currentTime;
}

void WorldRenderer::renderWorld(
  vk::CommandBuffer cmd_buf, vk::Image target_image, vk::ImageView target_image_view)
{
  ETNA_PROFILE_GPU(cmd_buf, renderWorld);

  if (skyMapNeedsRegeneration)
  {
    ETNA_PROFILE_GPU(cmd_buf, generateSkyMap);

    {
      ETNA_PROFILE_GPU(cmd_buf, generateCloudNoise);

      auto cloudNoiseInfo = etna::get_shader_program("cloud_noise");
      auto set = etna::create_descriptor_set(
        cloudNoiseInfo.getDescriptorLayoutId(0),
        cmd_buf,
        {etna::Binding{0, cloudNoise.genBinding(sampler.get(), vk::ImageLayout::eGeneral)}});
      auto vkSet = set.getVkSet();
      auto layout = generateCloudNoisePipeline.getVkPipelineLayout();
      cmd_buf.bindPipeline(
        vk::PipelineBindPoint::eCompute, generateCloudNoisePipeline.getVkPipeline());
      cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
      etna::flush_barriers(cmd_buf);
      cmd_buf.dispatch(
        cloudNoiseResolution / 8, cloudNoiseResolution / 8, cloudNoiseResolution / 8);
    }

    auto skyMapInfo = etna::get_shader_program("sky_map");
    auto set = etna::create_descriptor_set(
      skyMapInfo.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0,
         skyMap.genBinding(
           sampler.get(), vk::ImageLayout::eGeneral, {.type = vk::ImageViewType::e2DArray})},
       etna::Binding{
         1, cloudNoise.genBinding(cloudSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
    auto vkSet = set.getVkSet();
    auto layout = generateSkyMapPipeline.getVkPipelineLayout();
    struct SkyPushConstants
    {
      glm::vec4 sunDir;
      glm::vec4 sunColor;
      glm::vec4 cloudParams;
      glm::vec2 cloudHeights;
      glm::ivec2 steps;
    } pc{
      glm::vec4(glm::normalize(sunDir), 0.f),
      glm::vec4(sunColor, sunIntensity),
      {cloudCoverage, cloudDensity, cloudScale, cloudMaxDistance},
      {cloudMinHeight, cloudMaxHeight},
      {cloudSteps, cloudShadowSteps}};
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, generateSkyMapPipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
    cmd_buf.pushConstants<SkyPushConstants>(layout, vk::ShaderStageFlagBits::eCompute, 0, pc);
    etna::flush_barriers(cmd_buf);
    cmd_buf.dispatch(skyMapResolution.x / localSize.x, skyMapResolution.y / localSize.y, 6);
    etna::set_state(
      cmd_buf,
      skyMap.get(),
      vk::PipelineStageFlagBits2::eFragmentShader,
      vk::AccessFlagBits2::eShaderRead,
      vk::ImageLayout::eShaderReadOnlyOptimal,
      vk::ImageAspectFlagBits::eColor);
    etna::flush_barriers(cmd_buf);
    skyMapNeedsRegeneration = false;
  }

  {
    if (heightMapNeedsRegeneration)
    {
      auto heightmapInfo = etna::get_shader_program("height_map");
      auto set = etna::create_descriptor_set(
        heightmapInfo.getDescriptorLayoutId(0),
        cmd_buf,
        {etna::Binding{0, heightMap.genBinding(sampler.get(), vk::ImageLayout::eGeneral)}});
      cmd_buf.bindPipeline(
        vk::PipelineBindPoint::eCompute, generateHeightMapPipeline.getVkPipeline());
      auto vkSet = set.getVkSet();
      cmd_buf.bindDescriptorSets(
        vk::PipelineBindPoint::eCompute,
        generateHeightMapPipeline.getVkPipelineLayout(),
        0,
        1,
        &vkSet,
        0,
        nullptr);

      auto pipelineLayout = generateHeightMapPipeline.getVkPipelineLayout();
      cmd_buf.pushConstants<GenerationParams>(
        pipelineLayout, vk::ShaderStageFlagBits::eCompute, 0, {genParams});
      etna::flush_barriers(cmd_buf);
      cmd_buf.dispatch(heightMapResolution.x / localSize.x, heightMapResolution.y / localSize.y, 1);
      heightMapNeedsRegeneration = false;
    }

    rocks.generateInstances(
      cmd_buf,
      heightMap,
      terrainSampler.get(),
      triangleGridResolution,
      worldViewProj,
      eye,
      rockDensity,
      rockDrawDistance,
      {rockMinSize, rockMaxSize});
    rocks.prepareRender(cmd_buf);

    auto terrainProgram = etna::get_shader_program("terrain");
    auto set = etna::create_descriptor_set(
      terrainProgram.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0, heightMap.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         1,
         sandTextures.albedo.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         2,
         sandTextures.roughness.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         4,
         grassTextures.albedo.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         5,
         grassTextures.roughness.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         7,
         rockTextures.albedo.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         8,
         rockTextures.roughness.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         10,
         snowTextures.albedo.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         11,
         snowTextures.roughness.genBinding(
           terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});

    auto vkSet = set.getVkSet();

    struct TerrainPushConstants
    {
      glm::mat4 mProjView;
      float materialMipLevel;
    } pc{worldViewProj, materialMipLevel};

    auto depthProgram = etna::get_shader_program("terrain_depth");
    auto depthSet = etna::create_descriptor_set(
      depthProgram.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
        0, heightMap.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
    auto vkDepthSet = depthSet.getVkSet();
    {
      ETNA_PROFILE_GPU(cmd_buf, depthPrepass);
      etna::RenderTargetState depthTargets(
        cmd_buf,
        {{0, 0}, {resolution.x, resolution.y}},
        {},
        {.image = depth.get(), .view = depth.getView({})});
      auto layout = terrainDepthPipeline.getVkPipelineLayout();
      cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, terrainDepthPipeline.getVkPipeline());
      cmd_buf.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics, layout, 0, 1, &vkDepthSet, 0, nullptr);
      cmd_buf.pushConstants<TerrainPushConstants>(layout, vk::ShaderStageFlagBits::eVertex, 0, pc);
      cmd_buf.draw(triangleGridResolution.x * triangleGridResolution.y * 6, 1, 0, 0);
      rocks.render(cmd_buf, worldViewProj, true);
    }

    {
      ETNA_PROFILE_GPU(cmd_buf, renderGBuffer);

      etna::RenderTargetState renderTargets(
        cmd_buf,
        {{0, 0}, {resolution.x, resolution.y}},
        {{.image = gBufferAlbedo.get(), .view = gBufferAlbedo.getView({})},
         {.image = gBufferNormal.get(), .view = gBufferNormal.getView({})}},
        {.image = depth.get(), .view = depth.getView({}), .loadOp = vk::AttachmentLoadOp::eLoad});

      cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, terrainPipeline.getVkPipeline());
      cmd_buf.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics,
        terrainPipeline.getVkPipelineLayout(),
        0,
        1,
        &vkSet,
        0,
        nullptr);
      cmd_buf.pushConstants<TerrainPushConstants>(
        terrainPipeline.getVkPipelineLayout(),
        vk::ShaderStageFlagBits::eFragment | vk::ShaderStageFlagBits::eVertex,
        0,
        pc);

      cmd_buf.draw(triangleGridResolution.x * triangleGridResolution.y * 6, 1, 0, 0);
      rocks.render(cmd_buf, worldViewProj);
    }
  }

  struct LightingConstants
  {
    glm::mat4 inverseProjView;
    glm::vec4 lightPos;
    glm::vec4 eye;
    glm::vec4 lightColor;
  } lighting{
    glm::inverse(worldViewProj),
    glm::vec4(lightPos, 1.f),
    glm::vec4(eye, 1.f),
    glm::vec4(lightColor[0], lightColor[1], lightColor[2], 1.f)};
  etna::set_state(
    cmd_buf,
    constants.get(),
    vk::PipelineStageFlagBits2::eTransfer,
    vk::AccessFlagBits2::eTransferWrite);
  etna::flush_barriers(cmd_buf);
  cmd_buf.updateBuffer(constants.get(), 0, sizeof(lighting), &lighting);
  etna::set_state(
    cmd_buf,
    constants.get(),
    vk::PipelineStageFlagBits2::eFragmentShader,
    vk::AccessFlagBits2::eUniformRead);

  {
    ETNA_PROFILE_GPU(cmd_buf, renderDecals);

    auto program = etna::get_shader_program("decals");
    for (auto& decal : decals)
    {
      auto set = etna::create_descriptor_set(
        program.getDescriptorLayoutId(0),
        cmd_buf,
        {etna::Binding{
           0,
           gBufferAlbedo.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{
           1,
           gBufferNormal.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{
           3,
           depth.genBinding(terrainSampler.get(), vk::ImageLayout::eDepthStencilReadOnlyOptimal)},
         etna::Binding{4, constants.genBinding()},
         etna::Binding{
           5,
           decal.textures->albedo.genBinding(
             terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{
           6,
           decal.textures->roughness.genBinding(
             terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
         etna::Binding{
           7,
           decal.textures->height.genBinding(
             terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
      auto vkSet = set.getVkSet();
      auto model = glm::translate(glm::mat4(1.f), decal.position) *
        glm::rotate(glm::mat4(1.f), decal.rotation, glm::vec3(0.f, 1.f, 0.f)) *
        glm::scale(glm::mat4(1.f), decal.size);
      struct DecalPushConstants
      {
        glm::mat4 worldToDecal;
        glm::vec4 strength;
      } pc{
        glm::inverse(model),
        {decalOpacity, decalColorStrength, decalNormalStrength, decalRoughnessStrength}};
      {
        etna::RenderTargetState renderTargets(
          cmd_buf,
          {{0, 0}, {resolution.x, resolution.y}},
          {{.image = decalAlbedo.get(), .view = decalAlbedo.getView({})},
           {.image = decalNormal.get(), .view = decalNormal.getView({})}},
          {});
        auto layout = decalPipeline.getVkPipelineLayout();
        cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, decalPipeline.getVkPipeline());
        cmd_buf.bindDescriptorSets(
          vk::PipelineBindPoint::eGraphics, layout, 0, 1, &vkSet, 0, nullptr);
        cmd_buf.pushConstants<DecalPushConstants>(
          layout, vk::ShaderStageFlagBits::eFragment, 0, pc);
        cmd_buf.draw(3, 1, 0, 0);
      }
      std::swap(gBufferAlbedo, decalAlbedo);
      std::swap(gBufferNormal, decalNormal);
    }
  }

  {
    ETNA_PROFILE_GPU(cmd_buf, deferredLighting);

    auto program = etna::get_shader_program("deferred");
    auto set = etna::create_descriptor_set(
      program.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0,
         gBufferAlbedo.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         1,
         gBufferNormal.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         3, depth.genBinding(terrainSampler.get(), vk::ImageLayout::eDepthStencilReadOnlyOptimal)},
       etna::Binding{4, constants.genBinding()},
       etna::Binding{
         5,
         skyMap.genBinding(
           skySampler.get(),
           vk::ImageLayout::eShaderReadOnlyOptimal,
           {.type = vk::ImageViewType::eCube})}});
    auto vkSet = set.getVkSet();
    etna::RenderTargetState renderTargets(
      cmd_buf,
      {{0, 0}, {resolution.x, resolution.y}},
      {{.image = hdrImage.get(), .view = hdrImage.getView({})}},
      {});
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, deferredPipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(
      vk::PipelineBindPoint::eGraphics,
      deferredPipeline.getVkPipelineLayout(),
      0,
      1,
      &vkSet,
      0,
      nullptr);
    cmd_buf.draw(3, 1, 0, 0);
  }

  {
    ETNA_PROFILE_GPU(cmd_buf, luminance);

    etna::set_state(
      cmd_buf,
      luminanceStats.get(),
      vk::PipelineStageFlagBits2::eTransfer,
      vk::AccessFlagBits2::eTransferWrite);
    if (exposureNeedsInitialization)
    {
      etna::set_state(
        cmd_buf,
        exposure.get(),
        vk::PipelineStageFlagBits2::eTransfer,
        vk::AccessFlagBits2::eTransferWrite);
    }
    etna::flush_barriers(cmd_buf);
    cmd_buf.fillBuffer(
      luminanceStats.get(), 0, sizeof(uint32_t), std::numeric_limits<uint32_t>::max());
    cmd_buf.fillBuffer(luminanceStats.get(), sizeof(uint32_t), VK_WHOLE_SIZE, 0);
    if (exposureNeedsInitialization)
    {
      cmd_buf.fillBuffer(exposure.get(), 0, VK_WHOLE_SIZE, 0);
      exposureNeedsInitialization = false;
    }

    etna::set_state(
      cmd_buf,
      luminanceStats.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderRead | vk::AccessFlagBits2::eShaderWrite);
    auto program = etna::get_shader_program("luminance");
    auto set = etna::create_descriptor_set(
      program.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0, hdrImage.genBinding(copySampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{1, luminanceStats.genBinding()}});
    auto vkSet = set.getVkSet();
    auto layout = luminancePipeline.getVkPipelineLayout();
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, luminancePipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
    etna::flush_barriers(cmd_buf);
    cmd_buf.dispatch((resolution.x + 15) / 16, (resolution.y + 15) / 16, 1);
  }

  {
    ETNA_PROFILE_GPU(cmd_buf, histogram);

    auto program = etna::get_shader_program("histogram");
    auto set = etna::create_descriptor_set(
      program.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0, hdrImage.genBinding(copySampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{1, luminanceStats.genBinding()}});
    etna::set_state(
      cmd_buf,
      luminanceStats.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderRead | vk::AccessFlagBits2::eShaderWrite,
      ForceSetState::eTrue);
    auto vkSet = set.getVkSet();
    auto layout = histogramPipeline.getVkPipelineLayout();
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, histogramPipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
    etna::flush_barriers(cmd_buf);
    cmd_buf.dispatch((resolution.x + 15) / 16, (resolution.y + 15) / 16, 1);
  }

  {
    ETNA_PROFILE_GPU(cmd_buf, exposure);

    etna::set_state(
      cmd_buf,
      luminanceStats.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderRead);
    etna::set_state(
      cmd_buf,
      exposure.get(),
      vk::PipelineStageFlagBits2::eComputeShader,
      vk::AccessFlagBits2::eShaderRead | vk::AccessFlagBits2::eShaderWrite);
    auto program = etna::get_shader_program("exposure");
    auto set = etna::create_descriptor_set(
      program.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{1, luminanceStats.genBinding()}, etna::Binding{2, exposure.genBinding()}});
    auto vkSet = set.getVkSet();
    auto layout = exposurePipeline.getVkPipelineLayout();
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eCompute, exposurePipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eCompute, layout, 0, 1, &vkSet, 0, nullptr);
    cmd_buf.pushConstants<float>(layout, vk::ShaderStageFlagBits::eCompute, 0, deltaTime);
    etna::flush_barriers(cmd_buf);
    cmd_buf.dispatch(1, 1, 1);
  }

  {
    ETNA_PROFILE_GPU(cmd_buf, copy);

    etna::set_state(
      cmd_buf,
      exposure.get(),
      vk::PipelineStageFlagBits2::eFragmentShader,
      vk::AccessFlagBits2::eShaderRead);
    auto program = etna::get_shader_program("copy");
    auto set = etna::create_descriptor_set(
      program.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
         0, hdrImage.genBinding(copySampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{1, exposure.genBinding()},
       etna::Binding{
         2, colorLut.genBinding(copySampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
    auto vkSet = set.getVkSet();
    etna::RenderTargetState renderTargets(
      cmd_buf,
      {{0, 0}, {resolution.x, resolution.y}},
      {{.image = target_image, .view = target_image_view}},
      {});
    auto layout = copyPipeline.getVkPipelineLayout();
    cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, copyPipeline.getVkPipeline());
    cmd_buf.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, layout, 0, 1, &vkSet, 0, nullptr);
    struct CopyPushConstants
    {
      uint32_t tonemappingEnabled;
      uint32_t colorCorrectionEnabled;
    } pc{static_cast<uint32_t>(tonemappingEnabled), static_cast<uint32_t>(colorCorrectionEnabled)};
    cmd_buf.pushConstants<CopyPushConstants>(layout, vk::ShaderStageFlagBits::eFragment, 0, pc);
    cmd_buf.draw(3, 1, 0, 0);
  }
}

void WorldRenderer::drawGui()
{
  ImGui::Begin("Simple render settings");
  ImGui::Checkbox("Tonemapping", &tonemappingEnabled);
  ImGui::Checkbox("Color correction", &colorCorrectionEnabled);
  ImGui::SliderFloat("Island radius", &genParams.r, 0.f, 1.f);
  ImGui::SliderFloat("Bank width", &genParams.bank_width, 0.f, 1.f);
  ImGui::SliderFloat("Island center x", &genParams.x, -1.f, 1.f);
  ImGui::SliderFloat("Island center y", &genParams.y, -1.f, 1.f);

  if (ImGui::Button("Regenerate noise", {200, 20}))
  {
    heightMapNeedsRegeneration = true;
  }

  ImGui::SliderFloat(
    "Material mip level",
    &materialMipLevel,
    0,
    static_cast<float>(sandTextures.albedo.getMipLevelCount() - 1));
  ImGui::SliderFloat3("Light color", lightColor, 0.f, 1.f);
  ImGui::SliderFloat("Light X", &lightPos.x, -1.f, 1.f);
  ImGui::SliderFloat("Light Y", &lightPos.y, 1.f, 10.f);
  ImGui::SliderFloat("Light Z", &lightPos.z, -1.f, 1.f);

  ImGui::SliderFloat("Rock density", &rockDensity, 0.f, 1.f);
  ImGui::SliderFloat("Rock draw distance", &rockDrawDistance, 0.5f, 30.f);
  ImGui::SliderFloat("Rock min size", &rockMinSize, 0.02f, rockMaxSize);
  ImGui::SliderFloat("Rock max size", &rockMaxSize, rockMinSize, 0.5f);

  ImGui::SliderFloat("Decal opacity", &decalOpacity, 0.f, 1.f);
  ImGui::SliderFloat("Decal color strength", &decalColorStrength, 0.f, 1.f);
  ImGui::SliderFloat("Decal normal strength", &decalNormalStrength, 0.f, 1.f);
  ImGui::SliderFloat("Decal roughness strength", &decalRoughnessStrength, 0.f, 1.f);

  bool skySettingsChanged = ImGui::SliderFloat("Sun azimuth", &sunAzimuth, -180.f, 180.f);
  skySettingsChanged |= ImGui::SliderFloat("Sun elevation", &sunElevation, 0.f, 90.f);
  if (skySettingsChanged)
  {
    float azimuth = glm::radians(sunAzimuth);
    float elevation = glm::radians(sunElevation);
    sunDir = {
      glm::cos(elevation) * glm::cos(azimuth),
      glm::sin(elevation),
      glm::cos(elevation) * glm::sin(azimuth)};
  }
  skySettingsChanged |= ImGui::SliderFloat3("Sun color", &sunColor.x, 0.f, 1.f);
  skySettingsChanged |= ImGui::SliderFloat("Sun intensity", &sunIntensity, 0.f, 30.f);
  skySettingsChanged |= ImGui::SliderFloat("Cloud coverage", &cloudCoverage, 0.f, 1.f);
  skySettingsChanged |= ImGui::SliderFloat("Cloud density", &cloudDensity, 0.f, 1.f);
  skySettingsChanged |= ImGui::SliderFloat("Cloud scale", &cloudScale, 0.001f, 0.1f);
  skySettingsChanged |=
    ImGui::SliderFloat("Cloud min height", &cloudMinHeight, 1.f, cloudMaxHeight - 1.f);
  skySettingsChanged |=
    ImGui::SliderFloat("Cloud max height", &cloudMaxHeight, cloudMinHeight + 1.f, 500.f);
  skySettingsChanged |= ImGui::SliderFloat("Cloud max distance", &cloudMaxDistance, 100.f, 3000.f);
  skySettingsChanged |= ImGui::SliderInt("Cloud steps", &cloudSteps, 8, 128);
  skySettingsChanged |= ImGui::SliderInt("Cloud shadow steps", &cloudShadowSteps, 0, 16);
  skyMapNeedsRegeneration |= skySettingsChanged;

  ImGui::End();
}
