#include <AssetsImage.hpp>
#include <AssetsModel.hpp>
#include <SpeciesEgg.hpp>
#include <SpeciesFolder.hpp>

#include <algorithm>
#include <format>

#include "folder/FolderYaml.hpp"

namespace dwe::species {

namespace {

constexpr std::string_view TextFolder = "text/";
constexpr std::string_view YamlExtension = ".yaml";
constexpr std::string_view GlbMagic = "glTF";

std::string folderTextOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

core::Result<std::string> readText(const assets::FileSystem& files,
                                   const std::filesystem::path& root, std::string_view file) {
  return files.readFile(root / file).transform(folderTextOf);
}

core::Result<void> requireFiles(std::span<const std::string> listed,
                                std::span<const std::string_view> required) {
  for (std::string_view file : required) {
    if (!std::ranges::contains(listed, file)) {
      return core::fail(std::format("{} is missing", file));
    }
  }
  return {};
}

core::Result<void> checkFiles(const assets::FileSystem& files, const std::filesystem::path& root,
                              std::span<const std::string> listed,
                              const SpeciesFolderLimits& limits) {
  if (listed.size() > limits.maxFiles) {
    return core::fail(std::format("more than {} files", limits.maxFiles));
  }
  std::uint64_t total = 0;
  for (const std::string& file : listed) {
    if (!std::ranges::any_of(SpeciesFileExtensions,
                             [&](std::string_view kind) { return file.ends_with(kind); })) {
      return core::fail(std::format("{}: only yaml, glb, png and ogg files", file));
    }
    auto size = files.fileSize(root / file);
    if (!size) {
      return std::unexpected{size.error()};
    }
    if (*size > limits.maxFileBytes) {
      return core::fail(std::format("{}: bigger than {} bytes", file, limits.maxFileBytes));
    }
    total += *size;
  }
  if (total > limits.maxTotalBytes) {
    return core::fail(std::format("bigger than {} bytes in all", limits.maxTotalBytes));
  }
  return requireFiles(listed, RequiredSpeciesFiles);
}

core::Result<void> checkModel(const assets::FileSystem& files, const std::filesystem::path& root,
                              const SpeciesFolderLimits& limits) {
  auto model = files.readFile(root / "model.glb");
  if (!model) {
    return std::unexpected{model.error()};
  }
  if (model->size() < GlbMagic.size() || !folderTextOf(*model).starts_with(GlbMagic)) {
    return core::fail("model.glb: no binary glTF");
  }
  // The rest of the model is checked when it loads.
  const auto summary = assets::readModel(*model);
  if (!summary) {
    return {};
  }
  for (const assets::PngHeader& image : summary->embeddedImages) {
    if (image.width > limits.maxTextureSide || image.height > limits.maxTextureSide) {
      return core::fail(std::format("model.glb: a {}x{} texture, larger than {}x{}", image.width,
                                    image.height, limits.maxTextureSide, limits.maxTextureSide));
    }
  }
  return {};
}

core::Result<void> checkEgg(const assets::FileSystem& files, const std::filesystem::path& root,
                            std::span<const std::string> listed) {
  for (std::string_view file : ModelSpeciesFiles) {
    if (std::ranges::contains(listed, file)) {
      return core::fail(std::format("{}: an egg has none, it is the shared egg painted by {}", file,
                                    EggSkinFile));
    }
  }
  if (!std::ranges::contains(listed, EggSkinFile)) {
    return {};
  }
  auto header = files.readFile(root / EggSkinFile).and_then([](const std::vector<std::byte>& png) {
    return assets::inspectPng(png);
  });
  if (!header) {
    return core::fail(std::format("{}: {}", EggSkinFile, header.error().message));
  }
  if (header->width != EggSkinWidth || header->height != EggSkinHeight) {
    return core::fail(std::format("{}: {}x{}, it must be {}x{}", EggSkinFile, header->width,
                                  header->height, EggSkinWidth, EggSkinHeight));
  }
  return {};
}

core::Result<void> checkLook(const assets::FileSystem& files, const std::filesystem::path& root,
                             std::span<const std::string> listed, bool egg,
                             const SpeciesFolderLimits& limits) {
  if (egg) {
    return checkEgg(files, root, listed);
  }
  return requireFiles(listed, ModelSpeciesFiles).and_then([&] {
    return checkModel(files, root, limits);
  });
}

} // namespace

core::Result<SpeciesFolder> SpeciesFolder::read(const assets::FileSystem& files,
                                                const std::filesystem::path& root,
                                                const SpeciesFolderLimits& limits) {
  auto listed = files.listFiles(root);
  if (!listed) {
    return std::unexpected{listed.error()};
  }
  std::ranges::sort(*listed);
  if (auto checked = checkFiles(files, root, *listed, limits); !checked) {
    return std::unexpected{checked.error()};
  }
  auto species = readText(files, root, "species.yaml").and_then([](const std::string& text) {
    return parseSpeciesYaml(text, "species.yaml");
  });
  if (!species) {
    return std::unexpected{species.error()};
  }
  if (species->id.str() != root.filename().string()) {
    return core::fail(std::format("the folder must be named {}", species->id.str()));
  }
  const bool egg = species->egg();
  if (auto checked = checkLook(files, root, *listed, egg, limits); !checked) {
    return std::unexpected{checked.error()};
  }
  SpeciesFolder folder{root, std::move(*species), std::move(*listed)};
  if (auto read = folder.readExtras(files); !read) {
    return std::unexpected{read.error()};
  }
  if (auto hatch = egg ? hatchOf(folder.definition_, folder.edges_) : core::Result<std::string>{};
      !hatch) {
    return core::fail(std::format("{}: {}", HatchSpeciesFile, hatch.error().message));
  }
  folder.sounds_ = checkSpeciesSounds(files, root, folder.files_, folder.definition_.sounds);
  return folder;
}

core::Result<void> SpeciesFolder::readExtras(const assets::FileSystem& files) {
  if (has("evolution.yaml")) {
    auto edges = readText(files, root_, "evolution.yaml").and_then([&](const std::string& text) {
      return parseEdgesYaml(text, definition_.id, "evolution.yaml");
    });
    if (!edges) {
      return std::unexpected{edges.error()};
    }
    edges_ = std::move(*edges);
  }
  if (has("chart.yaml")) {
    auto chart = readText(files, root_, "chart.yaml").and_then([](const std::string& text) {
      return parseChartYaml(text, "chart.yaml");
    });
    if (!chart) {
      return std::unexpected{chart.error()};
    }
    chart_ = std::move(*chart);
  }
  for (const std::string& file : files_) {
    if (!file.starts_with(TextFolder) || !file.ends_with(YamlExtension)) {
      continue;
    }
    const std::string language =
        file.substr(TextFolder.size(), file.size() - TextFolder.size() - YamlExtension.size());
    auto text = readText(files, root_, file).and_then([&](const std::string& yaml) {
      return parseTextYaml(yaml, file);
    });
    if (!text) {
      return std::unexpected{text.error()};
    }
    texts_.insert_or_assign(language, std::move(*text));
  }
  return {};
}

const SpeciesText& SpeciesFolder::text(std::string_view language) const {
  const auto found = texts_.find(language);
  return found != texts_.end() ? found->second : texts_.at(std::string{SpeciesFallbackLanguage});
}

bool SpeciesFolder::has(std::string_view file) const {
  return std::ranges::binary_search(files_, file, std::less<>{});
}

} // namespace dwe::species
