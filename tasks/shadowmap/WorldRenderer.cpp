#include "WorldRenderer.hpp"

#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>
#include <etna/Profiling.hpp>
#include <etna/RenderTargetStates.hpp>
#include <glm/ext.hpp>

#include <imgui.h>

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

  shadowMap = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{shadowMapResolution.x, shadowMapResolution.y, 1},
    .name = "shadow_map",
    .format = vk::Format::eD32Sfloat,
    .imageUsage =
      vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  depth = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "depth",
    .format = vk::Format::eD32Sfloat,
    .imageUsage =
      vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  gBufferAlbedo = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "gbuffer_albedo",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  gBufferNormal = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "gbuffer_normal",
    .format = vk::Format::eR8G8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  gBufferMaterial = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "gbuffer_material",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  decalAlbedo = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "decal_albedo",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  decalNormal = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "decal_normal",
    .format = vk::Format::eR8G8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  decalMaterial = ctx.createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{resolution.x, resolution.y, 1},
    .name = "decal_material",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled |
      vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst,
  });
  decalInstances = ctx.createBuffer(etna::Buffer::CreateInfo{
    .size = decals.size() * sizeof(DecalInstance),
    .bufferUsage = vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
    .name = "decal_instances",
  });
  constants = ctx.createBuffer(etna::Buffer::CreateInfo{
    .size = 2 * sizeof(glm::mat4) + 3 * sizeof(glm::vec4),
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
  etna::create_program("height_map", {SHADOWMAP_SHADERS_ROOT "heightmap.comp.spv"});
  etna::create_program(
    "terrain",
    {SHADOWMAP_SHADERS_ROOT "terrain.vert.spv", SHADOWMAP_SHADERS_ROOT "terrain.frag.spv"});
  etna::create_program("terrain_depth", {SHADOWMAP_SHADERS_ROOT "terrain.vert.spv"});
  etna::create_program(
    "deferred",
    {SHADOWMAP_SHADERS_ROOT "deferred.vert.spv", SHADOWMAP_SHADERS_ROOT "deferred.frag.spv"});
  etna::create_program(
    "decals", {SHADOWMAP_SHADERS_ROOT "decals.vert.spv", SHADOWMAP_SHADERS_ROOT "decals.frag.spv"});
}

void WorldRenderer::setupPipelines(vk::Format swapchain_format)
{
  auto& pipelineManager = etna::get_context().getPipelineManager();

  generateHeightMapPipeline =
    pipelineManager.createComputePipeline("height_map", etna::ComputePipeline::CreateInfo{});

  std::vector<vk::Format> colorFormats{
    gBufferAlbedo.getFormat(), gBufferNormal.getFormat(), gBufferMaterial.getFormat()};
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
      .fragmentShaderOutput = {.depthAttachmentFormat = depth.getFormat()},
      .dynamicStates =
        {
          vk::DynamicState::eViewport,
          vk::DynamicState::eScissor,
          vk::DynamicState::eDepthBias,
        },
    });
  rocks.setupPipeline(colorFormats, depth.getFormat());

  decalPipeline = pipelineManager.createGraphicsPipeline(
    "decals",
    etna::GraphicsPipeline::CreateInfo{
      .rasterizationConfig =
        vk::PipelineRasterizationStateCreateInfo{
          .polygonMode = vk::PolygonMode::eFill,
          .cullMode = vk::CullModeFlagBits::eFront,
          .frontFace = vk::FrontFace::eCounterClockwise,
          .lineWidth = 1.f,
        },
      .blendingConfig =
        {
          .attachments = std::vector<vk::PipelineColorBlendAttachmentState>(
            colorFormats.size(),
            vk::PipelineColorBlendAttachmentState{
              .blendEnable = vk::True,
              .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
              .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
              .colorBlendOp = vk::BlendOp::eAdd,
              .srcAlphaBlendFactor = vk::BlendFactor::eZero,
              .dstAlphaBlendFactor = vk::BlendFactor::eOne,
              .alphaBlendOp = vk::BlendOp::eAdd,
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
    auto proj = glm::perspectiveRH_ZO(
      glm::radians(packet.mainCam.fov), aspect, packet.mainCam.zFar, packet.mainCam.zNear);
    proj[1][1] *= -1;
    worldViewProj = proj * packet.mainCam.viewTm();

    eye = packet.mainCam.position;
  }

  shadowRadius = glm::length(glm::vec3(5.f, 0.5f, 5.f) + rockMaxSize * 1.2f);
  auto lightView = glm::lookAtRH(
    shadowCenter + glm::normalize(lightPos) * shadowRadius, shadowCenter, glm::vec3(0.f, 0.f, 1.f));
  auto lightProj = glm::orthoRH_ZO(
    -shadowRadius, shadowRadius, -shadowRadius, shadowRadius, shadowRadius * 2.f, 0.f);
  lightProj[1][1] *= -1;
  lightMatrix = lightProj * lightView;
}

void WorldRenderer::renderWorld(
  vk::CommandBuffer cmd_buf, vk::Image target_image, vk::ImageView target_image_view)
{
  ETNA_PROFILE_GPU(cmd_buf, renderWorld);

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

    struct TerrainPushConstants
    {
      glm::mat4 mProjView;
      float materialMipLevel;
    };

    {
      ETNA_PROFILE_GPU(cmd_buf, shadowMap);
      cmd_buf.setDepthBias(-1.f, 0.f, -5.f);

      rocks.generateInstances(
        cmd_buf,
        heightMap,
        terrainSampler.get(),
        triangleGridResolution,
        lightMatrix,
        shadowCenter,
        rockDensity,
        shadowRadius,
        {rockMinSize, rockMaxSize});
      rocks.prepareRender(cmd_buf);

      auto depthProgram = etna::get_shader_program("terrain_depth");
      auto set = etna::create_descriptor_set(
        depthProgram.getDescriptorLayoutId(0),
        cmd_buf,
        {etna::Binding{
          0, heightMap.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
      auto vkSet = set.getVkSet();
      etna::RenderTargetState shadowTargets(
        cmd_buf,
        {{0, 0}, {shadowMapResolution.x, shadowMapResolution.y}},
        {},
        {.image = shadowMap.get(),
         .view = shadowMap.getView({}),
         .clearDepthStencilValue = {0.f, 0}});
      auto layout = terrainDepthPipeline.getVkPipelineLayout();
      cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, terrainDepthPipeline.getVkPipeline());
      cmd_buf.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics, layout, 0, 1, &vkSet, 0, nullptr);
      TerrainPushConstants pc{lightMatrix, materialMipLevel};
      cmd_buf.pushConstants<TerrainPushConstants>(layout, vk::ShaderStageFlagBits::eVertex, 0, pc);
      cmd_buf.draw(triangleGridResolution.x * triangleGridResolution.y * 6, 1, 0, 0);
      rocks.render(cmd_buf, lightMatrix, true);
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

    TerrainPushConstants pc{worldViewProj, materialMipLevel};

    auto depthProgram = etna::get_shader_program("terrain_depth");
    auto depthSet = etna::create_descriptor_set(
      depthProgram.getDescriptorLayoutId(0),
      cmd_buf,
      {etna::Binding{
        0, heightMap.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)}});
    auto vkDepthSet = depthSet.getVkSet();
    {
      ETNA_PROFILE_GPU(cmd_buf, depthPrepass);
      cmd_buf.setDepthBias(0.f, 0.f, 0.f);
      etna::RenderTargetState depthTargets(
        cmd_buf,
        {{0, 0}, {resolution.x, resolution.y}},
        {},
        {.image = depth.get(), .view = depth.getView({}), .clearDepthStencilValue = {0.f, 0}});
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
         {.image = gBufferNormal.get(), .view = gBufferNormal.getView({})},
         {.image = gBufferMaterial.get(), .view = gBufferMaterial.getView({})}},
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
    glm::mat4 lightMatrix;
  } lighting{
    glm::inverse(worldViewProj),
    glm::vec4(lightPos, 0.f),
    glm::vec4(eye, 1.f),
    glm::vec4(lightColor[0], lightColor[1], lightColor[2], 1.f),
    lightMatrix};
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
    vk::PipelineStageFlagBits2::eVertexShader | vk::PipelineStageFlagBits2::eFragmentShader,
    vk::AccessFlagBits2::eUniformRead);

  {
    ETNA_PROFILE_GPU(cmd_buf, renderDecals);

    std::vector<DecalInstance> instances;
    std::vector<etna::Binding> bindings{
      etna::Binding{
        1, gBufferNormal.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
      etna::Binding{
        2,
        gBufferMaterial.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
      etna::Binding{
        3, depth.genBinding(terrainSampler.get(), vk::ImageLayout::eDepthStencilReadOnlyOptimal)},
      etna::Binding{4, constants.genBinding()},
      etna::Binding{8, decalInstances.genBinding()}};
    for (size_t i = 0; i < decals.size(); ++i)
    {
      auto& decal = decals[i];
      auto model = glm::translate(glm::mat4(1.f), decal.position) *
        glm::rotate(glm::mat4(1.f), decal.rotation, glm::vec3(0.f, 1.f, 0.f)) *
        glm::scale(glm::mat4(1.f), decal.size);
      instances.push_back(DecalInstance{
        worldViewProj * model,
        glm::inverse(model),
        {decalOpacity, decalColorStrength, decalNormalStrength, decalRoughnessStrength}});
      bindings.emplace_back(
        5,
        decal.textures->albedo.genBinding(
          terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal),
        static_cast<uint32_t>(i));
      bindings.emplace_back(
        6,
        decal.textures->roughness.genBinding(
          terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal),
        static_cast<uint32_t>(i));
      bindings.emplace_back(
        7,
        decal.textures->height.genBinding(
          terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal),
        static_cast<uint32_t>(i));
    }
    etna::set_state(
      cmd_buf,
      decalInstances.get(),
      vk::PipelineStageFlagBits2::eTransfer,
      vk::AccessFlagBits2::eTransferWrite);
    etna::flush_barriers(cmd_buf);
    cmd_buf.updateBuffer(
      decalInstances.get(), 0, instances.size() * sizeof(DecalInstance), instances.data());
    etna::set_state(
      cmd_buf,
      decalInstances.get(),
      vk::PipelineStageFlagBits2::eVertexShader | vk::PipelineStageFlagBits2::eFragmentShader,
      vk::AccessFlagBits2::eShaderRead);

    std::vector<etna::Image*> sources{&gBufferAlbedo, &gBufferNormal, &gBufferMaterial};
    std::vector<etna::Image*> targets{&decalAlbedo, &decalNormal, &decalMaterial};
    for (size_t i = 0; i < sources.size(); ++i)
    {
      etna::set_state(
        cmd_buf,
        sources[i]->get(),
        vk::PipelineStageFlagBits2::eTransfer,
        vk::AccessFlagBits2::eTransferRead,
        vk::ImageLayout::eTransferSrcOptimal,
        vk::ImageAspectFlagBits::eColor);
      etna::set_state(
        cmd_buf,
        targets[i]->get(),
        vk::PipelineStageFlagBits2::eTransfer,
        vk::AccessFlagBits2::eTransferWrite,
        vk::ImageLayout::eTransferDstOptimal,
        vk::ImageAspectFlagBits::eColor);
      etna::flush_barriers(cmd_buf);
      vk::ImageCopy region{
        .srcSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1},
        .dstSubresource = {vk::ImageAspectFlagBits::eColor, 0, 0, 1},
        .extent = {resolution.x, resolution.y, 1},
      };
      cmd_buf.copyImage(
        sources[i]->get(),
        vk::ImageLayout::eTransferSrcOptimal,
        targets[i]->get(),
        vk::ImageLayout::eTransferDstOptimal,
        {region});
    }
    auto program = etna::get_shader_program("decals");
    auto set = etna::create_descriptor_set(program.getDescriptorLayoutId(0), cmd_buf, bindings);
    auto vkSet = set.getVkSet();
    {
      etna::RenderTargetState renderTargets(
        cmd_buf,
        {{0, 0}, {resolution.x, resolution.y}},
        {{.image = decalAlbedo.get(),
          .view = decalAlbedo.getView({}),
          .loadOp = vk::AttachmentLoadOp::eLoad},
         {.image = decalNormal.get(),
          .view = decalNormal.getView({}),
          .loadOp = vk::AttachmentLoadOp::eLoad},
         {.image = decalMaterial.get(),
          .view = decalMaterial.getView({}),
          .loadOp = vk::AttachmentLoadOp::eLoad}},
        {});
      auto layout = decalPipeline.getVkPipelineLayout();
      cmd_buf.bindPipeline(vk::PipelineBindPoint::eGraphics, decalPipeline.getVkPipeline());
      cmd_buf.bindDescriptorSets(
        vk::PipelineBindPoint::eGraphics, layout, 0, 1, &vkSet, 0, nullptr);
      cmd_buf.draw(36, static_cast<uint32_t>(decals.size()), 0, 0);
    }
    std::swap(gBufferAlbedo, decalAlbedo);
    std::swap(gBufferNormal, decalNormal);
    std::swap(gBufferMaterial, decalMaterial);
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
         2,
         gBufferMaterial.genBinding(terrainSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
       etna::Binding{
         3, depth.genBinding(terrainSampler.get(), vk::ImageLayout::eDepthStencilReadOnlyOptimal)},
       etna::Binding{4, constants.genBinding()},
       etna::Binding{
         5,
         shadowMap.genBinding(
           shadowSampler.get(), vk::ImageLayout::eDepthStencilReadOnlyOptimal)}});
    auto vkSet = set.getVkSet();
    etna::RenderTargetState renderTargets(
      cmd_buf,
      {{0, 0}, {resolution.x, resolution.y}},
      {{.image = target_image, .view = target_image_view}},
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
}

void WorldRenderer::drawGui()
{
  ImGui::Begin("Simple render settings");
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

  ImGui::End();
}
