#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <SpeciesDefinition.hpp>
#include <SpeciesSounds.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::species {

// What a species folder may hold (D10: data only, no code).
struct SpeciesFolderLimits {
  std::size_t maxFiles = 256;
  std::uint64_t maxFileBytes = std::uint64_t{32} * 1024 * 1024;
  std::uint64_t maxTotalBytes = std::uint64_t{64} * 1024 * 1024;
  // The longest side of a texture in model.glb: the renderer draws it as it is, with mipmaps.
  std::uint32_t maxTextureSide = 2048;
};

inline constexpr std::array<std::string_view, 2> RequiredSpeciesFiles{"species.yaml",
                                                                      "text/en.yaml"};
// Required too, except in an egg, which has neither: every egg is the shared egg mesh.
inline constexpr std::array<std::string_view, 2> ModelSpeciesFiles{"model.glb", "contract.yaml"};
// An egg's own look: the shell painted over the shared egg mesh (EggSkinWidth x EggSkinHeight).
inline constexpr std::string_view EggSkinFile = "egg.png";
inline constexpr std::uint32_t EggSkinWidth = 128;
inline constexpr std::uint32_t EggSkinHeight = 64;
// An egg's file: the baby it hatches into.
inline constexpr std::string_view HatchSpeciesFile = "evolution.yaml";
inline constexpr std::array<std::string_view, 4> SpeciesFileExtensions{".yaml", ".glb", ".png",
                                                                       ".ogg"};
// The language a species must have its text in, and the one a missing language falls back to.
inline constexpr std::string_view SpeciesFallbackLanguage = "en";

// One species folder, read and checked (apps/docs/modding/species.md): its species.yaml, its
// edges, its chart hint and its texts, and the files it has. The folder's name is its id.
class SpeciesFolder {
public:
  static core::Result<SpeciesFolder> read(const assets::FileSystem& files,
                                          const std::filesystem::path& root,
                                          const SpeciesFolderLimits& limits = {});

  [[nodiscard]] const SpeciesDefinition& definition() const { return definition_; }
  [[nodiscard]] const SpeciesId& id() const { return definition_.id; }
  [[nodiscard]] std::span<const SpeciesEdge> edges() const { return edges_; }
  [[nodiscard]] const ChartHint& chart() const { return chart_; }
  [[nodiscard]] const SpeciesTexts& texts() const { return texts_; }
  // Its text in a language, or the English one.
  [[nodiscard]] const SpeciesText& text(std::string_view language) const;
  // Its files, relative to the root with '/' between folders, sorted.
  [[nodiscard]] std::span<const std::string> files() const { return files_; }
  [[nodiscard]] bool has(std::string_view file) const;
  [[nodiscard]] const std::filesystem::path& root() const { return root_; }
  // Its sound files that play, and the ones left out.
  [[nodiscard]] const CheckedSpeciesSounds& sounds() const { return sounds_; }

private:
  SpeciesFolder(std::filesystem::path root, SpeciesDefinition definition,
                std::vector<std::string> files)
      : root_(std::move(root)), definition_(std::move(definition)), files_(std::move(files)) {}

  // Its edges, chart hint and texts.
  core::Result<void> readExtras(const assets::FileSystem& files);

  std::filesystem::path root_;
  SpeciesDefinition definition_;
  std::vector<SpeciesEdge> edges_;
  ChartHint chart_;
  SpeciesTexts texts_;
  std::vector<std::string> files_;
  CheckedSpeciesSounds sounds_;
};

} // namespace dwe::species
