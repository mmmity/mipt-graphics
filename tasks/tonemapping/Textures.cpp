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
#include <glm/glm.hpp>
#include <limits>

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

  auto cmdBuf = cmd_mgr.start();
  ETNA_CHECK_VK_RESULT(cmdBuf.begin(vk::CommandBufferBeginInfo{}));
  int32_t mipWidth = decoded.width;
  int32_t mipHeight = decoded.height;
  for (uint32_t level = 1; level < mipLevels; ++level)
  {
    int32_t nextWidth = std::max(1, mipWidth / 2);
    int32_t nextHeight = std::max(1, mipHeight / 2);
    etna::set_state(
      cmdBuf,
      image.get(),
      vk::PipelineStageFlagBits2::eTransfer,
      vk::AccessFlagBits2::eTransferRead | vk::AccessFlagBits2::eTransferWrite,
      vk::ImageLayout::eGeneral,
      vk::ImageAspectFlagBits::eColor,
      ForceSetState::eTrue);
    etna::flush_barriers(cmdBuf);
    vk::ImageBlit region{
      .srcSubresource = {vk::ImageAspectFlagBits::eColor, level - 1, 0, 1},
      .srcOffsets = {{vk::Offset3D{0, 0, 0}, vk::Offset3D{mipWidth, mipHeight, 1}}},
      .dstSubresource = {vk::ImageAspectFlagBits::eColor, level, 0, 1},
      .dstOffsets = {{vk::Offset3D{0, 0, 0}, vk::Offset3D{nextWidth, nextHeight, 1}}},
    };
    cmdBuf.blitImage(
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
    cmdBuf,
    image.get(),
    vk::PipelineStageFlagBits2::eFragmentShader,
    vk::AccessFlagBits2::eShaderRead,
    vk::ImageLayout::eShaderReadOnlyOptimal,
    vk::ImageAspectFlagBits::eColor);
  etna::flush_barriers(cmdBuf);
  ETNA_CHECK_VK_RESULT(cmdBuf.end());
  cmd_mgr.submitAndWait(cmdBuf);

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

etna::Image load_color_lut(
  const fs::path& original_path,
  const fs::path& corrected_path,
  etna::BlockingTransferHelper& uploader,
  etna::OneShotCmdMgr& cmd_mgr)
{
  auto original = load_image(original_path, false);
  auto corrected = load_image(corrected_path, false);
  if (original.width != corrected.width || original.height != corrected.height)
  {
    throw std::runtime_error("Color correction images must have the same dimensions");
  }

  int size = 32;
  int cellCount = size * size * size;
  std::vector<glm::vec3> colors(cellCount, glm::vec3(0.f));
  std::vector<uint32_t> counts(cellCount, 0);
  for (size_t pixel = 0; pixel < original.pixels.size(); pixel += 4)
  {
    int r = std::to_integer<int>(original.pixels[pixel]) * size / 256;
    int g = std::to_integer<int>(original.pixels[pixel + 1]) * size / 256;
    int b = std::to_integer<int>(original.pixels[pixel + 2]) * size / 256;
    int index = r + size * (g + size * b);
    colors[index] += glm::vec3(
      std::to_integer<int>(corrected.pixels[pixel]),
      std::to_integer<int>(corrected.pixels[pixel + 1]),
      std::to_integer<int>(corrected.pixels[pixel + 2]));
    ++counts[index];
  }

  std::vector<int> filledCells;
  for (int i = 0; i < cellCount; ++i)
  {
    if (counts[i] != 0)
    {
      colors[i] /= static_cast<float>(counts[i]);
      filledCells.push_back(i);
    }
  }

  std::vector<std::byte> pixels(cellCount * 4);
  for (int i = 0; i < cellCount; ++i)
  {
    int nearest = i;
    if (counts[i] == 0)
    {
      int minDistance = std::numeric_limits<int>::max();
      glm::ivec3 cell{i % size, i / size % size, i / (size * size)};
      for (int candidate : filledCells)
      {
        glm::ivec3 other{candidate % size, candidate / size % size, candidate / (size * size)};
        auto delta = cell - other;
        int distance = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
        if (distance < minDistance)
        {
          minDistance = distance;
          nearest = candidate;
        }
      }
    }
    for (int channel = 0; channel < 3; ++channel)
    {
      pixels[i * 4 + channel] =
        static_cast<std::byte>(static_cast<uint8_t>(colors[nearest][channel] + 0.5f));
    }
    pixels[i * 4 + 3] = std::byte{255};
  }

  auto image = etna::get_context().createImage(etna::Image::CreateInfo{
    .extent = {32, 32, 32},
    .name = "color_lut",
    .format = vk::Format::eR8G8B8A8Unorm,
    .imageUsage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eTransferDst,
    .type = vk::ImageType::e3D,
  });
  uploader.uploadImage(cmd_mgr, image, 0, 0, pixels);
  return image;
}
