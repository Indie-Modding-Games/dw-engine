#pragma once

#include <dwe/test_support/temp_folder.hpp>

#include <filesystem>
#include <format>
#include <string>
#include <string_view>

namespace dwe::species::test {

inline constexpr std::string_view ModelBytes = "glTF made-up model";

inline std::string speciesYaml(std::string_view id, std::string_view extra = {}) {
  return std::format("format: 1\nid: {}\nlevel: 4\nstats: {{hp: 1200, brains: 90}}\n{}", id, extra);
}

inline std::string contractYaml(std::string_view contentId) {
  return std::format("model: model.glb\nskeleton: \"{}\"\njoint_parents: [-1, 0]\n"
                     "animations: [anim_00]\n",
                     contentId);
}

// A species folder that reads, under `root`/`id`, with an English and a Spanish name.
inline void writeSpecies(const test_support::TempFolder& root, std::string_view id,
                         std::string_view evolution = {}, std::string_view extra = {}) {
  const std::filesystem::path folder{id};
  const std::string author{id.substr(0, id.find('.'))};
  const std::string name{id.substr(id.find('.') + 1)};
  root.write(folder / "species.yaml", speciesYaml(id, extra));
  root.write(folder / "model.glb", ModelBytes);
  root.write(folder / "contract.yaml", contractYaml(std::format("{}:{}", author, name)));
  root.write(folder / "text/en.yaml", std::format("name: \"{} en\"\n", name));
  root.write(folder / "text/es.yaml", std::format("name: \"{} es\"\n", name));
  if (!evolution.empty()) {
    root.write(folder / "evolution.yaml", evolution);
  }
}

} // namespace dwe::species::test
