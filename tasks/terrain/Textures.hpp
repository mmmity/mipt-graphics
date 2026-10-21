#pragma once

#include <etna/BlockingTransferHelper.hpp>
#include <etna/Image.hpp>
#include <etna/OneShotCmdMgr.hpp>

#include <filesystem>
#include <string_view>

struct Textures {
  etna::Image albedo;
  etna::Image roughness;
  etna::Image height;
};

namespace fs = std::filesystem;

Textures loadTextures(const fs::path &albedoPath, const fs::path &roughnessPath,
                      const fs::path &heightPath, const std::string &name,
                      etna::BlockingTransferHelper &uploader,
                      etna::OneShotCmdMgr &cmdMgr);
