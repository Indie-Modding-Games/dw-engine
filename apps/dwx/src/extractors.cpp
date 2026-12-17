#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <vector>

#include "audio_extractors.hpp"
#include "effect_extractors.hpp"
#include "extractor.hpp"
#include "image_extractors.hpp"
#include "map_extractors.hpp"
#include "model_extractors.hpp"
#include "overlay_extractor.hpp"
#include "padding_extractor.hpp"
#include "script_extractors.hpp"
#include "table_extractors.hpp"
#include "video_extractors.hpp"

namespace dwe::dwx {

namespace {

// Every extractor, most specific first: CHDAT/ALLTIM.TIM is a pack before it is a .TIM file.
constexpr std::array ExtractorRegistry = {
    Extractor{.name = "tim_pack", .handles = handlesTimPack, .extract = extractTimPack},
    Extractor{.name = "stacked_tim", .handles = handlesStackedTims, .extract = extractStackedTims},
    Extractor{.name = "tim_file", .handles = handlesTimFile, .extract = extractTimFile},
    Extractor{.name = "executable", .handles = handlesExecutable, .extract = extractExecutable},
    Extractor{.name = "boot_config", .handles = handlesBootConfig, .extract = extractBootConfig},
    Extractor{.name = "map", .handles = handlesMapFile, .extract = extractMapFile},
    Extractor{
        .name = "map_background", .handles = handlesMapBackground, .extract = extractMapBackground},
    Extractor{.name = "arena_collision",
              .handles = handlesArenaCollision,
              .extract = extractArenaCollision},
    Extractor{
        .name = "digimon_model", .handles = handlesDigimonModel, .extract = extractDigimonModel},
    Extractor{.name = "static_model", .handles = handlesStaticModel, .extract = extractStaticModel},
    Extractor{.name = "sound_bank", .handles = handlesSoundFile, .extract = extractSoundFile},
    Extractor{.name = "event_script", .handles = handlesScriptFile, .extract = extractScriptFile},
    Extractor{.name = "overlay", .handles = handlesOverlay, .extract = extractOverlay},
    Extractor{.name = "padding", .handles = handlesPadding, .extract = extractPadding},
    Extractor{.name = "effect", .handles = handlesEffectFile, .extract = extractEffectFile},
    Extractor{.name = "movie", .handles = handlesMovie, .extract = extractMovie},
};

} // namespace

std::string outputPath(const OutputFile& output) {
  return output.id.str() + "." + output.extension;
}

core::Result<OutputFile> yamlOutput(const core::Result<assets::AssetId>& id,
                                    const core::Result<std::string>& text) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return OutputFile{
      .id = *id, .extension = "yaml", .bytes = std::vector<std::byte>(bytes.begin(), bytes.end())};
}

core::Result<OutputFile> yamlOutput(const core::Result<assets::AssetId>& id,
                                    const core::YamlNode& node) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  return yamlOutput(id, core::emitYaml(node));
}

core::Result<std::vector<std::byte>> Disc::readFile(std::string_view path) const {
  const formats::disc::IsoFile* file = findFile(path);
  if (file == nullptr) {
    return core::fail(std::format("{} is not on the disc", path));
  }
  return formats::disc::readIsoFile(source(), *file);
}

std::vector<const formats::disc::IsoFile*> Disc::filesNamed(std::string_view name) const {
  std::vector<const formats::disc::IsoFile*> named;
  for (const formats::disc::IsoFile& file : volume().files) {
    if (file.path == name ||
        (file.path.ends_with(name) && file.path[file.path.size() - name.size() - 1] == '/')) {
      named.push_back(&file);
    }
  }
  return named;
}

std::span<const Extractor> extractors() {
  return ExtractorRegistry;
}

const Extractor* findExtractor(std::span<const Extractor> registry, std::string_view path) {
  for (const auto& extractor : registry) {
    if (extractor.handles(path)) {
      return &extractor;
    }
  }
  return nullptr;
}

} // namespace dwe::dwx
