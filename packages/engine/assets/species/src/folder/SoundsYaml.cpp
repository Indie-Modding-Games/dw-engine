#include "folder/SoundsYaml.hpp"

#include <AssetsSpeciesSounds.hpp>
#include <SpeciesId.hpp>

#include <format>

namespace dwe::species {

namespace {

constexpr std::string_view LikeKey = "like";

void readLike(assets::YamlReader& reader, const core::YamlNode& node, SpeciesSounds& sounds) {
  const std::string like = reader.text(node);
  const auto id = SpeciesId::parse(like);
  if (reader.ok() && (!id || !id->isOriginal())) {
    reader.fail(node, "sounds: like names a base species by its id, such as piyo");
    return;
  }
  sounds.like = like;
}

} // namespace

SpeciesSounds readSpeciesSounds(assets::YamlReader& reader, const core::YamlNode& node) {
  SpeciesSounds sounds;
  if (!node.isMapping()) {
    reader.fail(node, "sounds: maps sound keys to .ogg files, and like to a base species");
    return sounds;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (entry.key == LikeKey) {
      readLike(reader, entry.value, sounds);
    } else if (assets::findSpeciesSoundEvent(entry.key) == nullptr) {
      reader.fail(entry.value, std::format("sounds: no sound is named {}", entry.key));
    } else {
      sounds.files.insert_or_assign(entry.key, reader.text(entry.value));
    }
  }
  return sounds;
}

} // namespace dwe::species
