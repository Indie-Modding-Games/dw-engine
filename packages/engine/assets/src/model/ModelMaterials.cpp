#include <AssetsImage.hpp>

#include <cgltf.h>

#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "model/GltfFields.hpp"
#include "model/ModelReader.hpp"

namespace dwe::assets {

namespace {

constexpr std::string_view PngMimeType = "image/png";
constexpr std::uint8_t MaxSemiTransparency = 3;

// The PNG bytes of image i, checked to be embedded.
core::Result<std::span<const std::byte>> imageBytes(const cgltf_data& data, cgltf_size i) {
  const cgltf_image& image = data.images[i];
  if (image.buffer_view == nullptr || image.buffer_view->buffer->data == nullptr) {
    return core::fail(std::format("image {} is not embedded in the model", i));
  }
  if (image.mime_type == nullptr || std::string_view{image.mime_type} != PngMimeType) {
    return core::fail(std::format("image {} is not a PNG", i));
  }
  const cgltf_buffer_view& view = *image.buffer_view;
  return std::span{static_cast<const std::byte*>(view.buffer->data) + view.offset, view.size};
}

// Every header first: the pixels of all the images together must fit the budget before any is
// decoded.
core::Result<void> checkImagePixels(const cgltf_data& data) {
  std::size_t pixels = 0;
  for (cgltf_size i = 0; i < data.images_count; ++i) {
    const auto bytes = imageBytes(data, i);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    const auto header = inspectPng(*bytes);
    if (!header) {
      return core::fail(std::format("image {}: {}", i, header.error().message));
    }
    pixels += std::size_t{header->width} * header->height;
    if (pixels > MaxModelImagePixels) {
      return core::fail(std::format("image {}: more than {} pixels in the model's images", i,
                                    MaxModelImagePixels));
    }
  }
  return {};
}

core::Result<void> readBaseColor(const cgltf_data& data, const cgltf_material& material,
                                 ModelMaterial& out, const std::string& owner) {
  if (material.has_pbr_metallic_roughness == 0) {
    return {};
  }
  const cgltf_pbr_metallic_roughness& pbr = material.pbr_metallic_roughness;
  out.baseColor = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2],
                   pbr.base_color_factor[3]};
  const cgltf_texture* texture = pbr.base_color_texture.texture;
  if (texture == nullptr) {
    return {};
  }
  if (texture->image == nullptr) {
    return core::fail(std::format("{}: its texture has no image", owner));
  }
  if (pbr.base_color_texture.texcoord != 0) {
    return core::fail(
        std::format("{}: only the first set of texture coordinates is supported", owner));
  }
  out.image = indexIn(texture->image, data.images);
  return {};
}

core::Result<void> readAlphaMode(const cgltf_material& material, ModelMaterial& out,
                                 const std::string& owner) {
  switch (material.alpha_mode) {
  case cgltf_alpha_mode_opaque:
    out.alphaMode = AlphaMode::Opaque;
    break;
  case cgltf_alpha_mode_mask:
    out.alphaMode = AlphaMode::Mask;
    break;
  case cgltf_alpha_mode_blend:
    out.alphaMode = AlphaMode::Blend;
    break;
  case cgltf_alpha_mode_max_enum:
    return core::fail(std::format("{}: unknown alpha mode", owner));
  }
  return {};
}

core::Result<void> readMaterialExtras(const cgltf_material& material, ModelMaterial& out,
                                      const std::string& owner) {
  auto extras = parseExtras(material.extras, owner);
  if (!extras) {
    return std::unexpected{extras.error()};
  }
  if (!*extras) {
    return {};
  }
  auto blending = extrasNumber(**extras, "blending", MaxSemiTransparency, owner);
  if (!blending) {
    return std::unexpected{blending.error()};
  }
  out.blending = static_cast<SemiTransparency>(blending->value_or(0));
  auto texture = extrasVram(**extras, "image", owner);
  auto clut = extrasVram(**extras, "clut", owner);
  if (!texture || !clut) {
    return std::unexpected{!texture ? texture.error() : clut.error()};
  }
  out.texture = *texture;
  out.clut = *clut;
  return {};
}

core::Result<ModelMaterial> readMaterial(const cgltf_data& data, cgltf_size i) {
  const cgltf_material& material = data.materials[i];
  const std::string owner = std::format("material {}", i);
  ModelMaterial out;
  out.name = material.name != nullptr ? material.name : "";
  if (auto result = readBaseColor(data, material, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  if (auto result = readAlphaMode(material, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  out.alphaCutoff = material.alpha_cutoff;
  out.unlit = material.unlit != 0;
  out.doubleSided = material.double_sided != 0;
  if (auto result = readMaterialExtras(material, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  return out;
}

} // namespace

core::Result<void> readModelImages(const cgltf_data& data, ModelData& model) {
  if (auto checked = checkImagePixels(data); !checked) {
    return checked;
  }
  for (cgltf_size i = 0; i < data.images_count; ++i) {
    const auto bytes = imageBytes(data, i);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    auto decoded = decodePng(*bytes);
    if (!decoded) {
      return core::fail(std::format("image {}: {}", i, decoded.error().message));
    }
    model.images.push_back(std::move(*decoded));
  }
  return {};
}

core::Result<void> readModelMaterials(const cgltf_data& data, ModelData& model) {
  for (cgltf_size i = 0; i < data.materials_count; ++i) {
    auto material = readMaterial(data, i);
    if (!material) {
      return std::unexpected{material.error()};
    }
    model.materials.push_back(std::move(*material));
  }
  return {};
}

} // namespace dwe::assets
