#include "App.hpp"

#include <etna/Etna.hpp>
#include <etna/GlobalContext.hpp>
#include <etna/PipelineManager.hpp>


App::App()
  : resolution{1280, 720}
  , useVsync{true}
{
  // First, we need to initialize Vulkan, which is not trivial because
  // extensions are required for just about anything.
  {
    // GLFW tells us which extensions it needs to present frames to the OS window.
    // Actually rendering anything to a screen is optional in Vulkan, you can
    // alternatively save rendered frames into files, send them over network, etc.
    // Instance extensions do not depend on the actual GPU, only on the OS.
    auto glfwInstExts = windowing.getRequiredVulkanInstanceExtensions();

    std::vector<const char*> instanceExtensions{glfwInstExts.begin(), glfwInstExts.end()};

    // We also need the swapchain device extension to get access to the OS
    // window from inside of Vulkan on the GPU.
    // Device extensions require HW support from the GPU.
    // Generally, in Vulkan, we call the GPU a "device" and the CPU/OS combination a "host."
    std::vector<const char*> deviceExtensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    // Etna does all of the Vulkan initialization heavy lifting.
    // You can skip figuring out how it works for now.
    etna::initialize(etna::InitParams{
      .applicationName = "Local Shadertoy 2",
      .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
      .instanceExtensions = instanceExtensions,
      .deviceExtensions = deviceExtensions,
      // Replace with an index if etna detects your preferred GPU incorrectly
      .physicalDeviceIndexOverride = {},
      .numFramesInFlight = 1,
    });
  }

  // Next, we need a magical Etna helper to send commands to the GPU.
  // How it is actually performed is not trivial, but we can skip this for now.
  commandManager = etna::get_context().createPerFrameCmdMgr();

  // Now we can create an OS window
  osWindow = windowing.createWindow(OsWindow::CreateInfo{
    .resolution = resolution,
  });

  auto surface = osWindow->createVkSurface(etna::get_context().getInstance());

  vkWindow = etna::get_context().createWindow(etna::Window::CreateInfo{
    .surface = std::move(surface),
  });

  // But we also need to hook the OS window up to Vulkan manually!
  {
    auto [w, h] = vkWindow->recreateSwapchain(etna::Window::DesiredProperties{
      .resolution = {resolution.x, resolution.y},
      .vsync = useVsync,
      .numFramesInFlight = static_cast<uint32_t>(commandManager->getCmdBufferCount()),
    });

    // Technically, Vulkan might fail to initialize a swapchain with the requested
    // resolution and pick a different one. This, however, does not occur on platforms
    // we support. Still, it's better to follow the "intended" path.
    resolution = {w, h};
  }

  etna::create_program(
    "main",
    {LOCAL_SHADERTOY2_SHADERS_ROOT "main.frag.spv", LOCAL_SHADERTOY2_SHADERS_ROOT "main.vert.spv"});
  etna::create_program(
    "ground",
    {LOCAL_SHADERTOY2_SHADERS_ROOT "ground.frag.spv",
     LOCAL_SHADERTOY2_SHADERS_ROOT "main.vert.spv"});
  etna::create_program(
    "shroom",
    {LOCAL_SHADERTOY2_SHADERS_ROOT "shroom.frag.spv",
     LOCAL_SHADERTOY2_SHADERS_ROOT "main.vert.spv"});
  etna::create_program(
    "frog",
    {LOCAL_SHADERTOY2_SHADERS_ROOT "frog.frag.spv", LOCAL_SHADERTOY2_SHADERS_ROOT "main.vert.spv"});

  sampler = etna::Sampler(etna::Sampler::CreateInfo{.name = "sampler"});
  repeatSampler = etna::Sampler(etna::Sampler::CreateInfo{
    .addressMode = vk::SamplerAddressMode::eRepeat,
    .name = "repeat_sampler",
  });
  groundTexture = etna::get_context().createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{1024, 1024, 1},
    .name = "ground_texture",
    .format = vk::Format::eR32G32B32A32Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  shroomTexture = etna::get_context().createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{1024, 1024, 1},
    .name = "shroom_texture",
    .format = vk::Format::eR32G32B32A32Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  frogTexture = etna::get_context().createImage(etna::Image::CreateInfo{
    .extent = vk::Extent3D{1024, 1024, 1},
    .name = "frog_texture",
    .format = vk::Format::eR32G32B32A32Sfloat,
    .imageUsage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
  });

  auto& pipelineManager = etna::get_context().getPipelineManager();

  // shroomShader = pipelineManager.createGraphicsPipeline("toy",
  // etna::GraphicsPipeline::CreateInfo{
  //   ""
  // });

  mainPipeline = pipelineManager.createGraphicsPipeline(
    "main",
    etna::GraphicsPipeline::CreateInfo{
      .rasterizationConfig = {},
      .fragmentShaderOutput =
        {
          .colorAttachmentFormats = {vkWindow->getCurrentFormat()},
        },
    });

  groundPipeline = pipelineManager.createGraphicsPipeline(
    "ground",
    etna::GraphicsPipeline::CreateInfo{
      .rasterizationConfig = {},
      .fragmentShaderOutput =
        {
          .colorAttachmentFormats = {vk::Format::eR32G32B32A32Sfloat},
        },
    });

  shroomPipeline = pipelineManager.createGraphicsPipeline(
    "shroom",
    etna::GraphicsPipeline::CreateInfo{
      .rasterizationConfig = {},
      .fragmentShaderOutput =
        {
          .colorAttachmentFormats = {vkWindow->getCurrentFormat()},
        },
    });

  frogPipeline = pipelineManager.createGraphicsPipeline(
    "frog",
    etna::GraphicsPipeline::CreateInfo{
      .rasterizationConfig = {},
      .fragmentShaderOutput =
        {
          .colorAttachmentFormats = {vkWindow->getCurrentFormat()},
        },
    });

  start = std::chrono::steady_clock::now();
}

App::~App()
{
  ETNA_CHECK_VK_RESULT(etna::get_context().getDevice().waitIdle());
}

void App::run()
{
  while (!osWindow->isBeingClosed())
  {
    windowing.poll();

    drawFrame();
  }

  // We need to wait for the GPU to execute the last frame before destroying
  // all resources and closing the application.
  ETNA_CHECK_VK_RESULT(etna::get_context().getDevice().waitIdle());
}

void App::drawFrame()
{
  // First, get a command buffer to write GPU commands into.
  auto currentCmdBuf = commandManager->acquireNext();

  // Next, tell Etna that we are going to start processing the next frame.
  etna::begin_frame();

  // And now get the image we should be rendering the picture into.
  auto nextSwapchainImage = vkWindow->acquireNext();

  // When window is minimized, we can't render anything in Windows
  // because it kills the swapchain, so we skip frames in this case.
  if (nextSwapchainImage)
  {
    auto [backbuffer, backbufferView, backbufferAvailableSem, backbufferReadyForPresentSem] =
      *nextSwapchainImage;

    ETNA_CHECK_VK_RESULT(currentCmdBuf.begin(vk::CommandBufferBeginInfo{}));
    {
      // First of all, we need to "initialize" th "backbuffer", aka the current swapchain
      // image, into a state that is appropriate for us working with it. The initial state
      // is considered to be "undefined" (aka "I contain trash memory"), by the way.
      // "Transfer" in vulkanese means "copy or blit".
      // Note that Etna sometimes calls this for you to make life simpler, read Etna's code!

      // The set_state doesn't actually record any commands, they are deferred to
      // the moment you call flush_barriers.
      // As with set_state, Etna sometimes flushes on it's own.
      // Usually, flushes should be placed before "action", i.e. compute dispatches
      // and blit/copy operations.
      // etna::flush_barriers(currentCmdBuf);

      {
        etna::RenderTargetState renderTargets(
          currentCmdBuf,
          {{0, 0}, {1024, 1024}},
          {{.image = groundTexture.get(), .view = groundTexture.getView({})}},
          {});

        currentCmdBuf.bindPipeline(
          vk::PipelineBindPoint::eGraphics, groundPipeline.getVkPipeline());

        std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - start;
        float iTime = elapsed.count();
        currentCmdBuf.pushConstants(
          mainPipeline.getVkPipelineLayout(),
          vk::ShaderStageFlagBits::eAllGraphics,
          0,
          sizeof(iTime),
          &iTime);
        currentCmdBuf.draw(3, 1, 0, 0);
      }

      {
        etna::RenderTargetState renderTargets(
          currentCmdBuf,
          {{0, 0}, {1024, 1024}},
          {{.image = shroomTexture.get(), .view = shroomTexture.getView({})}},
          {});

        currentCmdBuf.bindPipeline(
          vk::PipelineBindPoint::eGraphics, shroomPipeline.getVkPipeline());
        currentCmdBuf.draw(3, 1, 0, 0);
      }

      {
        etna::RenderTargetState renderTargets(
          currentCmdBuf,
          {{0, 0}, {1024, 1024}},
          {{.image = frogTexture.get(), .view = frogTexture.getView({})}},
          {});

        currentCmdBuf.bindPipeline(vk::PipelineBindPoint::eGraphics, frogPipeline.getVkPipeline());
        currentCmdBuf.draw(3, 1, 0, 0);
      }

      {
        auto mainInfo = etna::get_shader_program("main");

        auto set = etna::create_descriptor_set(
          mainInfo.getDescriptorLayoutId(0),
          currentCmdBuf,
          {
            etna::Binding{
              0, groundTexture.genBinding(sampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
            etna::Binding{
              1,
              shroomTexture.genBinding(
                repeatSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
            etna::Binding{
              2,
              frogTexture.genBinding(repeatSampler.get(), vk::ImageLayout::eShaderReadOnlyOptimal)},
          });

        etna::RenderTargetState renderTargets(
          currentCmdBuf,
          {{0, 0}, {resolution.x, resolution.y}},
          {{.image = backbuffer, .view = backbufferView}},
          {});

        currentCmdBuf.bindPipeline(vk::PipelineBindPoint::eGraphics, mainPipeline.getVkPipeline());
        currentCmdBuf.bindDescriptorSets(
          vk::PipelineBindPoint::eGraphics,
          mainPipeline.getVkPipelineLayout(),
          0,
          {set.getVkSet()},
          {});

        // pushing iTime
        std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - start;
        float iTime = elapsed.count();
        currentCmdBuf.pushConstants(
          mainPipeline.getVkPipelineLayout(),
          vk::ShaderStageFlagBits::eAllGraphics,
          0,
          sizeof(iTime),
          &iTime);
        currentCmdBuf.draw(3, 1, 0, 0);
      }

      // At the end of "rendering", we are required to change how the pixels of the
      // swpchain image are laid out in memory to something that is appropriate
      // for presenting to the window (while preserving the content of the pixels!).
      etna::set_state(
        currentCmdBuf,
        backbuffer,
        // This looks weird, but is correct. Ask about it later.
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        {},
        vk::ImageLayout::ePresentSrcKHR,
        vk::ImageAspectFlagBits::eColor);
      // And of course flush the layout transition.
      etna::flush_barriers(currentCmdBuf);
    }
    ETNA_CHECK_VK_RESULT(currentCmdBuf.end());

    // We are done recording GPU commands now and we can send them to be executed by the GPU.
    // Note that the GPU won't start executing our commands before the backbufferAvailableSem
    // semaphore is signalled, which will happen when the OS says that the next swapchain image
    // is ready, and the result image will be ready for present after backbufferReadyForPresent
    // is signalled by GPU
    auto renderingDone = commandManager->submit(
      std::move(currentCmdBuf),
      std::move(backbufferAvailableSem),
      std::move(backbufferReadyForPresentSem));

    // Finally, present the backbuffer the screen, but only after the GPU tells the OS
    // that it is done executing the command buffer via the renderingDone semaphore.
    const bool presented = vkWindow->present(std::move(renderingDone), backbufferView);

    if (!presented)
      nextSwapchainImage = std::nullopt;
  }

  etna::end_frame();

  // After a window us un-minimized, we need to restore the swapchain to continue rendering.
  if (!nextSwapchainImage && osWindow->getResolution() != glm::uvec2{0, 0})
  {
    auto [w, h] = vkWindow->recreateSwapchain(etna::Window::DesiredProperties{
      .resolution = {resolution.x, resolution.y},
      .vsync = useVsync,
      .numFramesInFlight = static_cast<uint32_t>(commandManager->getCmdBufferCount()),
    });
    ETNA_VERIFY((resolution == glm::uvec2{w, h}));
  }
}
