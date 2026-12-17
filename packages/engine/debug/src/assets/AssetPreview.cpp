#include "AssetPreview.hpp"

#include <AssetsImage.hpp>
#include <AssetsTexture.hpp>

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <span>
#include <utility>
#include <vector>

namespace dwe::debug {

namespace {

constexpr int MaxZoom = 16;
// A new preview starts at the largest whole zoom that keeps it within this many pixels.
constexpr std::uint32_t PreviewSide = 512;
constexpr ImVec4 ErrorColor{1.0F, 0.4F, 0.4F, 1.0F};

// A preview texture on the GPU and how its file stores it.
struct Upload {
  rhi::Texture texture;
  std::string_view stored;
};

core::Result<Upload> uploadPng(rhi::Device& device, std::span<const std::byte> bytes) {
  const auto image = assets::decodePng(bytes);
  if (!image) {
    return std::unexpected{image.error()};
  }
  // UNORM, like the swapchain: the pixels already hold sRGB values and the debug UI draws them as
  // they are.
  const std::array levels{std::span<const std::byte>{image->pixels}};
  auto texture = rhi::Texture::create(device, {.format = rhi::TextureFormat::Rgba8Unorm,
                                               .width = image->width,
                                               .height = image->height,
                                               .levels = levels});
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return Upload{.texture = std::move(*texture), .stored = "PNG"};
}

// Transcodes a cooked texture to BC7 if the GPU samples it, and to RGBA8 if not.
core::Result<Upload> uploadKtx2(rhi::Device& device, std::span<const std::byte> bytes) {
  const bool bc7 = rhi::supportsBc7(device);
  const auto data =
      assets::decodeKtx2(bytes, bc7 ? assets::TexelEncoding::Bc7 : assets::TexelEncoding::Rgba8);
  if (!data) {
    return std::unexpected{data.error()};
  }
  // UNORM even for sRGB colour, as with PNGs: the debug UI draws the stored values as they are.
  const std::vector<std::span<const std::byte>> levels{data->levels.begin(), data->levels.end()};
  auto texture = rhi::Texture::create(
      device, {.format = bc7 ? rhi::TextureFormat::Bc7Unorm : rhi::TextureFormat::Rgba8Unorm,
               .width = data->width,
               .height = data->height,
               .levels = levels});
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return Upload{.texture = std::move(*texture),
                .stored =
                    bc7 ? "KTX2 UASTC, transcoded to BC7" : "KTX2 UASTC, transcoded to RGBA8"};
}

void previewTextWrapped(const std::string& text) {
  ImGui::PushTextWrapPos(0.0F);
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
}

} // namespace

AssetPreview::~AssetPreview() {
  clear();
}

void AssetPreview::show(const assets::VirtualFileSystem& vfs, const assets::AssetId& id) {
  clear();
  error_.clear();
  const assets::AssetSource* source = vfs.resolve(id);
  if (source == nullptr ||
      (source->file.extension() != ".png" && source->file.extension() != ".ktx2")) {
    return;
  }
  auto bytes = vfs.read(id);
  if (!bytes) {
    error_ = bytes.error().message;
    return;
  }
  auto upload = source->file.extension() == ".png" ? uploadPng(*device_, *bytes)
                                                   : uploadKtx2(*device_, *bytes);
  if (!upload) {
    error_ = upload.error().message;
    return;
  }
  auto& texture = upload->texture;
  const VkDescriptorSet descriptor =
      ImGui_ImplVulkan_AddTexture(texture.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  zoom_ = static_cast<int>(std::clamp<std::uint32_t>(
      PreviewSide / std::max(texture.width(), texture.height()), 1, MaxZoom));
  shown_.emplace(Shown{.texture = std::move(texture),
                       .descriptor = descriptor,
                       .fileBytes = bytes->size(),
                       .stored = upload->stored});
}

void AssetPreview::clear() {
  if (shown_) {
    // The frame being recorded may already draw the old preview.
    device_->destroyLater(
        [descriptor = shown_->descriptor] { ImGui_ImplVulkan_RemoveTexture(descriptor); });
    shown_.reset();
  }
}

void AssetPreview::draw() {
  if (!error_.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
    previewTextWrapped(error_);
    ImGui::PopStyleColor();
    return;
  }
  if (!shown_) {
    previewTextWrapped(
        "No preview: the viewer shows PNG and KTX2 textures only. Models need the 3D render path.");
    return;
  }
  const rhi::Texture& texture = shown_->texture;
  ImGui::TextUnformatted(std::format("{}x{} pixels, {} bytes, {}", texture.width(),
                                     texture.height(), shown_->fileBytes, shown_->stored)
                             .c_str());
  ImGui::SetNextItemWidth(200);
  ImGui::SliderInt("zoom", &zoom_, 1, MaxZoom, "%dx");
  // The backend samples with linear filtering unless told otherwise; texels stay sharp squares with
  // nearest.
  ImDrawList* drawList = ImGui::GetWindowDrawList();
  drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest, nullptr);
  const auto zoom = static_cast<float>(zoom_);
  ImGui::Image(
      ImTextureRef{reinterpret_cast<ImTextureID>(shown_->descriptor)},
      {static_cast<float>(texture.width()) * zoom, static_cast<float>(texture.height()) * zoom});
  drawList->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear, nullptr);
}

} // namespace dwe::debug
