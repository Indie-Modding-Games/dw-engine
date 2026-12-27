#include <AssetsReadById.hpp>
#include <CardDuelMusic.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <format>

namespace dwe::game::card_duel {

namespace {

constexpr std::string_view MusicContext = "duel/music.yaml";

} // namespace

DuelTrack DuelMusic::trackFor(std::string_view theme) const {
  const auto own = themes.find(theme);
  const auto track = tracks.find(own == themes.end() ? byDefault : own->second);
  return track == tracks.end() ? DuelTrack{} : track->second;
}

core::Result<DuelMusic> parseDuelMusic(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, MusicContext, "the duel music",
                                           {"default", "tracks"}, {"won", "lost"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  DuelMusic music;
  music.byDefault = reader.text(reader.field(root, "default"));
  if (const core::YamlNode* won = root.find("won")) {
    music.won = reader.text(*won);
  }
  if (const core::YamlNode* lost = root.find("lost")) {
    music.lost = reader.text(*lost);
  }
  for (const core::YamlNode& node : reader.sequence(reader.field(root, "tracks"), "tracks")) {
    if (!reader.expectKeys(node, "a track", {"name", "calm"}, {"tense", "themes"})) {
      continue;
    }
    const std::string name = reader.text(reader.field(node, "name"));
    DuelTrack track{.calm = reader.text(reader.field(node, "calm")), .tense = {}};
    if (const core::YamlNode* tense = node.find("tense")) {
      track.tense = reader.text(*tense);
    }
    music.tracks.insert_or_assign(name, std::move(track));
    if (const core::YamlNode* themes = node.find("themes")) {
      for (const core::YamlNode& theme : reader.sequence(*themes, "themes")) {
        music.themes.insert_or_assign(reader.text(theme), name);
      }
    }
  }
  if (reader.ok() && !music.tracks.contains(music.byDefault)) {
    reader.fail(root, std::format("no track is called {}", music.byDefault));
  }
  return reader.finish(std::move(music), MusicContext);
}

core::Result<DuelMusic> loadDuelMusic(const assets::VirtualFileSystem& vfs) {
  auto id = assets::AssetId::parse(MusicAssetId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return DuelMusic{};
  }
  auto text = assets::readDocumentText(vfs, MusicAssetId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseDuelMusic(*text);
}

} // namespace dwe::game::card_duel
