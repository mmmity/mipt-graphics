#pragma once

#include <etna/Window.hpp>
#include <etna/PerFrameCmdMgr.hpp>
#include <etna/ComputePipeline.hpp>
#include <etna/GraphicsPipeline.hpp>
#include <etna/RenderTargetStates.hpp>
#include <etna/Image.hpp>
#include <etna/Sampler.hpp>

#include "wsi/OsWindowingManager.hpp"
#include "scene/SceneManager.hpp"

#include <chrono>


class App
{
public:
  App();
  ~App();

  void run();

private:
  void drawFrame();

private:
  OsWindowingManager windowing;
  std::unique_ptr<OsWindow> osWindow;

  glm::uvec2 resolution;
  bool useVsync;

  std::unique_ptr<etna::Window> vkWindow;
  std::unique_ptr<etna::PerFrameCmdMgr> commandManager;


  etna::GraphicsPipeline mainPipeline;
  etna::GraphicsPipeline groundPipeline;
  etna::GraphicsPipeline shroomPipeline;
  etna::GraphicsPipeline frogPipeline;
  etna::Image groundTexture;
  etna::Image shroomTexture;
  etna::Image frogTexture;
  etna::Sampler sampler;
  etna::Sampler repeatSampler;

  std::chrono::time_point<std::chrono::steady_clock> start;
};
