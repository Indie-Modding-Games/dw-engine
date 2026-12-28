#include <CardSounds.hpp>
#include <YamlReader.hpp>

#include <utility>

#include "load/OptionalDocument.hpp"

namespace dwe::game::card_duel {

namespace {

constexpr std::string_view SoundsContext = "duel/sounds.yaml";

} // namespace

core::Result<std::vector<CardSound>> parseCardSounds(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, SoundsContext, "the card sounds", {"sounds"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  std::vector<CardSound> sounds;
  for (const core::YamlNode& node : reader.sequence(reader.field(root, "sounds"), "sounds")) {
    if (!reader.expectKeys(node, "a sound", {"name", "volume", "files"}, {})) {
      continue;
    }
    CardSound sound{.name = reader.text(reader.field(node, "name")),
                    .volume = reader.number(reader.field(node, "volume")),
                    .files = {}};
    for (const core::YamlNode& file : reader.sequence(reader.field(node, "files"), "files")) {
      sound.files.push_back(reader.text(file));
    }
    if (reader.ok() && (sound.files.empty() || sound.volume < 0.0F || sound.volume > 1.0F)) {
      reader.fail(node, "a sound needs a file and a volume from 0 to 1");
    }
    sounds.push_back(std::move(sound));
  }
  return reader.finish(std::move(sounds), SoundsContext);
}

core::Result<std::vector<CardSound>> loadCardSounds(const assets::VirtualFileSystem& vfs) {
  return readOptional(vfs, SoundsAssetId, parseCardSounds);
}

} // namespace dwe::game::card_duel
