#include "field/battle/EffectModels.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/image_palettes.hpp>
#include <dwe/assets/indexed_image.hpp>
#include <dwe/assets/map_images.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/render/model_renderer.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "field/battle/BattleTypes.hpp"
#include "field/battle/EffectSheets.hpp"
#include "field/battle/StatusModels.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::battle::EffectPalettes;
// The effects' textures are 4-bit (their metadata's mode indexed4).
constexpr std::int32_t EffectTextureBits = 4;
constexpr std::size_t RgbaChannels = 4;
constexpr auto OpaqueAlpha = std::byte{0xFF};
core::Result<assets::ModelData> loadModelAt(const assets::VirtualFileSystem& files,
                                            std::string_view asset) {
  auto id = assets::AssetId::parse(asset);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return assets::loadModel(files, *id);
}

// The model drawn by the renderer; a model the renderer refuses becomes its error.
std::optional<EffectModelEntry> addModel(render::ModelRenderer& models,
                                         core::Result<assets::ModelData>& data) {
  if (!data) {
    return std::nullopt;
  }
  auto handle = models.add(*data);
  if (!handle) {
    data = std::unexpected{handle.error()};
    return std::nullopt;
  }
  return EffectModelEntry{.handle = *handle, .joints = data->skin ? data->skin->joints.size() : 0};
}

// The materials of the model on palette row `row` painted with `image` in `palette` instead. The
// model's own images keep a colour with STP opaque: its material mixes it.
void repaintMaterials(assets::ModelData& data, const assets::VirtualFileSystem& files,
                      std::uint32_t row, std::string_view image, std::int32_t palette) {
  for (const assets::ModelMaterial& material : data.materials) {
    if (!material.image || !material.clut || material.clut->y != row ||
        *material.image >= data.images.size()) {
      continue;
    }
    auto repainted = effectSheetImage(files, std::string{image}, palette, nullptr);
    assets::Image& target = data.images[*material.image];
    if (!repainted || repainted->width != target.width || repainted->height != target.height) {
      continue;
    }
    for (std::size_t alpha = 3; alpha < repainted->pixels.size(); alpha += 4) {
      if (repainted->pixels[alpha] == std::byte{assets::SemiTransparentAlpha}) {
        repainted->pixels[alpha] = std::byte{0xFF};
      }
    }
    target = std::move(*repainted);
  }
}

} // namespace

// The effect's model with the palette rows its scripts rewrote: a material on the effect's
// texture with a rewritten row of the texture's CLUT takes the texture in that row's colours, as
// the console draws it from VRAM. Only the rows its materials read make another model.
const EffectModelEntry* EffectModels::effectModel(const std::string& move,
                                                  const EffectPalettes& palettes) {
  EffectPalettes read;
  if (!palettes.empty()) {
    effectModel(move, {});
    for (const std::int32_t row : effectModelRows_[move]) {
      if (const auto found = palettes.find(row); found != palettes.end()) {
        read.insert(*found);
      }
    }
  }
  const auto key = std::pair{move, read};
  if (const auto found = effectModels_.find(key); found != effectModels_.end()) {
    return found->second ? &*found->second : nullptr;
  }
  auto data = loadModelAt(*core_.files, std::format("effect/{}/model", move));
  if (data) {
    std::set<std::int32_t> rows = repaintEffectModel(move, read, *data);
    if (read.empty()) {
      effectModelRows_[move] = std::move(rows);
    }
  }
  const std::optional<EffectModelEntry> entry = addModel(*core_.models, data);
  if (!data) {
    core::logWarning("battle: no model for the effect of {}: {}", move, data.error().message);
  }
  auto [at, inserted] = effectModels_.emplace(key, entry);
  return at->second ? &*at->second : nullptr;
}

const EffectModelEntry* EffectModels::statusModel(std::string_view model) {
  if (const auto found = statusModels_.find(model); found != statusModels_.end()) {
    return found->second ? &*found->second : nullptr;
  }
  auto data = loadModelAt(*core_.files, model);
  const std::optional<EffectModelEntry> entry = addModel(*core_.models, data);
  if (!data) {
    core::logWarning("battle: no model {} for the status visuals: {}", model, data.error().message);
  }
  auto [at, inserted] = statusModels_.emplace(std::string{model}, entry);
  return at->second ? &*at->second : nullptr;
}

const EffectModelEntry* EffectModels::repaintedStatusModel(std::string_view model,
                                                           std::uint32_t row,
                                                           std::string_view image,
                                                           std::int32_t palette) {
  const std::string key = std::format("{}#{}#{}", model, row, palette);
  if (const auto found = statusModels_.find(key); found != statusModels_.end()) {
    return found->second ? &*found->second : nullptr;
  }
  auto data = loadModelAt(*core_.files, model);
  if (data) {
    repaintMaterials(*data, *core_.files, row, image, palette);
  }
  const std::optional<EffectModelEntry> entry = addModel(*core_.models, data);
  if (!entry) {
    core::logWarning("battle: no model {} with palette {} for the battle visuals", model, palette);
  }
  auto [at, inserted] = statusModels_.emplace(key, entry);
  return at->second ? &*at->second : nullptr;
}

// Repaints the materials of the model on the effect's texture whose CLUT row `palettes` rewrote;
// returns the rows all of them read.
std::set<std::int32_t> EffectModels::repaintEffectModel(const std::string& move,
                                                        const EffectPalettes& palettes,
                                                        assets::ModelData& data) const {
  std::set<std::int32_t> rows;
  const std::string name = std::format("effect/{}/texture", move);
  auto meta = assets::AssetId::parse(std::format("{}{}", name, assets::ImageMetaSuffix));
  auto metaBytes = meta ? core_.files->read(*meta)
                        : core::Result<std::vector<std::byte>>{std::unexpected{meta.error()}};
  auto page = metaBytes ? assets::parseMapTexturePage(
                              EffectTextureBits, {},
                              std::string_view{reinterpret_cast<const char*>(metaBytes->data()),
                                               metaBytes->size()})
                        : core::Result<assets::MapTexturePage>{std::unexpected{metaBytes.error()}};
  if (!page) {
    core::logDebug("battle: no place of the effect texture of {}: {}", move, page.error().message);
    return rows;
  }
  for (const assets::ModelMaterial& material : data.materials) {
    const assets::VramPoint at{.x = static_cast<std::uint32_t>(page->vramX),
                               .y = static_cast<std::uint32_t>(page->vramY)};
    if (!material.image || !material.texture || !material.clut || *material.texture != at ||
        *material.image >= data.images.size()) {
      continue;
    }
    const auto row = static_cast<std::int32_t>(material.clut->y) - page->clutRow;
    rows.insert(row);
    const auto found = palettes.find(row);
    if (found == palettes.end()) {
      continue;
    }
    auto image = effectSheetImage(*core_.files, name, row, &found->second);
    assets::Image& target = data.images[*material.image];
    if (!image || image->width != target.width || image->height != target.height) {
      continue;
    }
    // The model's own images keep a colour with STP opaque: its material mixes it.
    for (std::size_t alpha = RgbaChannels - 1; alpha < image->pixels.size();
         alpha += RgbaChannels) {
      if (image->pixels[alpha] == std::byte{assets::SemiTransparentAlpha}) {
        image->pixels[alpha] = OpaqueAlpha;
      }
    }
    target = std::move(*image);
  }
  return rows;
}

} // namespace dwe::app
