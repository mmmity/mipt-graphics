#pragma once

#include <etna/BlockingTransferHelper.hpp>
#include <etna/Image.hpp>
#include <etna/OneShotCmdMgr.hpp>

#include <filesystem>
#include <string_view>

struct Textures
{
  etna::Image albedo;
  etna::Image roughness;
  etna::Image height;
};

namespace fs = std::filesystem;

Textures load_textures(
  const fs::path& albedo_path,
  const fs::path& roughness_path,
  const fs::path& height_path,
  const std::string& name,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr);
