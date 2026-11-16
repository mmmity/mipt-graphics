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

struct DecodedTexture
{
  uint32_t width = 0;
  uint32_t height = 0;
  vk::Format format = vk::Format::eUndefined;
  std::vector<std::byte> pixels{};
};

DecodedTexture load_image(const fs::path& path, bool is_gs)
{
  int width, height, channels;
  std::string filename = path.string();

  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> data(
    stbi_load(filename.c_str(), &width, &height, &channels, is_gs ? 1 : 4), &stbi_image_free);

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

etna::Image load_image(
  const fs::path& path,
  const std::string& name,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr,
  bool is_gs)
{
  DecodedTexture decoded = load_image(path, is_gs);
  uint32_t mipLevels = 1;
  for (uint32_t size = std::max(decoded.width, decoded.height); size > 1; size /= 2)
  {
    ++mipLevels;
  }
  auto image = etna::get_context().createImage(etna::Image::CreateInfo{
    .extent = {decoded.width, decoded.height, 1},
    .name = name,
    .format = decoded.format,
    .imageUsage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst |
      vk::ImageUsageFlagBits::eTransferSrc,
    .mipLevels = mipLevels,
  });

  std::span<const std::byte> bytes{decoded.pixels.data(), decoded.pixels.size()};

  uploader.uploadImage(cmd_mgr, image, 0, 0, bytes);

  auto cmd_buf = cmd_mgr.start();
  ETNA_CHECK_VK_RESULT(cmd_buf.begin(vk::CommandBufferBeginInfo{}));
  int32_t mipWidth = decoded.width;
  int32_t mipHeight = decoded.height;
  for (uint32_t level = 1; level < mipLevels; ++level)
  {
    int32_t nextWidth = std::max(1, mipWidth / 2);
    int32_t nextHeight = std::max(1, mipHeight / 2);
    etna::set_state(
      cmd_buf,
      image.get(),
      vk::PipelineStageFlagBits2::eTransfer,
      vk::AccessFlagBits2::eTransferRead | vk::AccessFlagBits2::eTransferWrite,
      vk::ImageLayout::eGeneral,
      vk::ImageAspectFlagBits::eColor,
      ForceSetState::eTrue);
    etna::flush_barriers(cmd_buf);
    vk::ImageBlit region{
      .srcSubresource = {vk::ImageAspectFlagBits::eColor, level - 1, 0, 1},
      .srcOffsets = {{vk::Offset3D{0, 0, 0}, vk::Offset3D{mipWidth, mipHeight, 1}}},
      .dstSubresource = {vk::ImageAspectFlagBits::eColor, level, 0, 1},
      .dstOffsets = {{vk::Offset3D{0, 0, 0}, vk::Offset3D{nextWidth, nextHeight, 1}}},
    };
    cmd_buf.blitImage(
      image.get(),
      vk::ImageLayout::eGeneral,
      image.get(),
      vk::ImageLayout::eGeneral,
      {region},
      vk::Filter::eLinear);
    mipWidth = nextWidth;
    mipHeight = nextHeight;
  }
  etna::set_state(
    cmd_buf,
    image.get(),
    vk::PipelineStageFlagBits2::eFragmentShader,
    vk::AccessFlagBits2::eShaderRead,
    vk::ImageLayout::eShaderReadOnlyOptimal,
    vk::ImageAspectFlagBits::eColor);
  etna::flush_barriers(cmd_buf);
  ETNA_CHECK_VK_RESULT(cmd_buf.end());
  cmd_mgr.submitAndWait(cmd_buf);

  return image;
}

Textures load_textures(
  const fs::path& albedo_path,
  const fs::path& roughness_path,
  const fs::path& height_path,
  const std::string& name,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr)
{
  return Textures{
    .albedo = load_image(albedo_path, name + "_albedo", uploader, cmd_mgr, false),
    .roughness = load_image(roughness_path, name + "_roughness", uploader, cmd_mgr, true),
    .height = load_image(height_path, name + "_height", uploader, cmd_mgr, true),
  };
}
