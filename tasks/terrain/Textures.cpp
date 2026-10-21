#include "Textures.hpp"

#include <stb_image.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <etna/Etna.hpp>

struct DecodedTexture {
  uint32_t width = 0;
  uint32_t height = 0;
  vk::Format format = vk::Format::eUndefined;
  std::vector<std::byte> pixels{};
};

DecodedTexture loadImage(const fs::path &path, bool is_gs) {
  int width, height, channels;
  std::string filename = path.string();

  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> data(
      stbi_load(filename.c_str(), &width, &height, &channels, is_gs ? 1 : 4),
      &stbi_image_free);

  DecodedTexture result{
      .width = static_cast<uint32_t>(width),
      .height = static_cast<uint32_t>(height),
      .format = is_gs ? vk::Format::eR8Unorm : vk::Format::eR8G8B8A8Srgb,
  };

  std::size_t size = static_cast<std::size_t>(width) * height * (is_gs ? 1 : 4);

  result.pixels.resize(size);
  std::memcpy(result.pixels.data(), data.get(), size);

  return result;
}

etna::Image loadImage(const fs::path &path, const std::string &name,
                      etna::BlockingTransferHelper &uploader,
                      etna::OneShotCmdMgr &cmdMgr, bool is_gs) {
  DecodedTexture decoded = loadImage(path, is_gs);
  auto image = etna::get_context().createImage(etna::Image::CreateInfo{
      .extent = {decoded.width, decoded.height, 1},
      .name = name,
      .format = decoded.format,
      .imageUsage = vk::ImageUsageFlagBits::eSampled |
                    vk::ImageUsageFlagBits::eTransferDst,
  });

  std::span<const std::byte> bytes{decoded.pixels.data(),
                                   decoded.pixels.size()};

  uploader.uploadImage(cmdMgr, image, 0, 0, bytes);

  return image;
}

Textures loadTextures(const fs::path &albedoPath, const fs::path &roughnessPath,
                      const fs::path &heightPath, const std::string &name,
                      etna::BlockingTransferHelper &uploader,
                      etna::OneShotCmdMgr &cmdMgr) {
  return Textures{
      .albedo =
          loadImage(albedoPath, name + "_albedo", uploader, cmdMgr, false),
      .roughness =
          loadImage(roughnessPath, name + "_roughness", uploader, cmdMgr, true),
      .height = loadImage(heightPath, name + "_height", uploader, cmdMgr, true),
  };
}
