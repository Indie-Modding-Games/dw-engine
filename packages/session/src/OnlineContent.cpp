#include <AssetId.hpp>
#include <AssetsSpeciesFiles.hpp>
#include <AssetsTableKinds.hpp>
#include <ContentId.hpp>
#include <CoreSha1.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <OnlineContent.hpp>
#include <Ruleset.hpp>
#include <RulesetPatches.hpp>
#include <SpeciesId.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

using core::YamlNode;

// packTables names a species' own finisher after it.
constexpr std::string_view FinisherSuffix = "_finisher";
constexpr std::string_view SpeciesNameKey = "name";
constexpr std::string_view SpeciesLevelKey = "level";
constexpr std::string_view EffectKey = "effect";
// The files of a species' folder a battle reads: the model's clips time its moves.
constexpr std::array<std::string_view, 3> SpeciesLeaves{"model", "contract", "animations"};
constexpr std::array<std::string_view, 2> EffectLeaves{"effect", "script"};

// Hashes with the length first, so "ab" + "c" and "a" + "bc" differ.
void addBytes(core::Sha1& hash, std::span<const std::byte> bytes) {
  const auto size = static_cast<std::uint64_t>(bytes.size());
  hash.update(std::as_bytes(std::span{&size, 1}));
  hash.update(bytes);
}

void addText(core::Sha1& hash, std::string_view text) {
  addBytes(hash, std::as_bytes(std::span{text.data(), text.size()}));
}

core::Result<void> addNode(core::Sha1& hash, const YamlNode& node) {
  return core::emitYaml(node).transform([&](const std::string& text) { addText(hash, text); });
}

core::Result<void> addAsset(core::Sha1& hash, const assets::VirtualFileSystem& files,
                            std::string_view name) {
  const auto id = assets::AssetId::parse(name);
  if (!id || files.resolve(*id) == nullptr) {
    return {};
  }
  return files.read(*id).transform([&](const std::vector<std::byte>& bytes) {
    addText(hash, name);
    addBytes(hash, bytes);
  });
}

// The row without its text, and without its number when the engine gave it: that one depends on
// the packs mounted.
YamlNode comparedRow(const YamlNode& row, bool withName, bool withIndex) {
  YamlNode compared = YamlNode::mapping();
  for (const core::YamlEntry& entry : row.entries()) {
    if ((withName || entry.key != SpeciesNameKey) &&
        (withIndex || entry.key != assets::EntryIndexKey)) {
      compared.set(entry.key, entry.value);
    }
  }
  return compared;
}

class ContentHasher {
public:
  ContentHasher(const ruleset::Ruleset& rules, const assets::VirtualFileSystem& files)
      : rules_{rules}, files_{files} {
    for (std::string& id : installedSpecies(files)) {
      species_.try_emplace(std::move(id));
    }
  }

  core::Result<OnlineContent> run() {
    addText(base_, rules_.id());
    addText(base_, rules_.info().version);
    for (const std::string& link : rules_.info().chain) {
      addText(base_, link);
    }
    for (const auto& [name, section] : rules_.sections()) {
      addText(base_, name);
      if (auto added = addNode(base_, section.node); !added) {
        return std::unexpected{added.error()};
      }
    }
    for (const auto& [role, id] : rules_.tables()) {
      if (auto added = addTable(role, id); !added) {
        return std::unexpected{added.error()};
      }
    }
    OnlineContent content{.hash = core::toHex(base_.finish()), .species = {}};
    for (auto& [id, hash] : species_) {
      if (auto added = addSpeciesFiles(id, hash); !added) {
        return std::unexpected{added.error()};
      }
      net::ContentPrint print = told_[id];
      print.print = core::toHex(hash.finish());
      content.species.emplace(id, std::move(print));
    }
    return content;
  }

private:
  core::Result<void> addTable(const std::string& role, const assets::AssetId& id) {
    addText(base_, role);
    const auto kinds = assets::composedTableKinds();
    const auto kind = std::ranges::find(kinds, role, &assets::TableKind::role);
    if (kind == kinds.end()) {
      return addAsset(base_, files_, id.str());
    }
    auto composed = ruleset::readRulesetTableText(files_, rules_, role);
    if (!composed) {
      return std::unexpected{composed.error()};
    }
    auto table = core::parseYaml(composed->text);
    if (!table) {
      return std::unexpected{table.error()};
    }
    if (!table->isMapping()) {
      return addNode(base_, *table);
    }
    for (const core::YamlEntry& part : table->entries()) {
      addText(base_, part.key);
      const auto section =
          std::ranges::find(kind->composition->sections, part.key, &assets::EntrySection::section);
      const bool byEntry = section != kind->composition->sections.end() && part.value.isSequence();
      if (auto added = byEntry ? addRows(*section, part.value, composed->engineNumbered)
                               : addNode(base_, part.value);
          !added) {
        return added;
      }
    }
    return {};
  }

  core::Result<void> addRows(const assets::EntrySection& section, const YamlNode& rows,
                             const std::set<std::string, std::less<>>& engineNumbered) {
    for (const YamlNode& row : rows.items()) {
      const YamlNode* key = row.isMapping() ? row.find(section.entryKey) : nullptr;
      if (key == nullptr || !key->isScalar()) {
        if (auto added = addNode(base_, row); !added) {
          return added;
        }
        continue;
      }
      const auto owner = ownerOf(key->text());
      core::Sha1& hash = owner == species_.end() ? base_ : owner->second;
      const bool ownNumber = !section.numbered || !engineNumbered.contains(key->text());
      const YamlNode compared = comparedRow(row, owner == species_.end(), ownNumber);
      addText(hash, section.section);
      if (auto added = addNode(hash, compared); !added) {
        return added;
      }
      if (owner != species_.end()) {
        noteText(owner->first, key->text(), row);
      }
    }
    return {};
  }

  // The installed species a row belongs to: its own, or its finisher's.
  std::map<std::string, core::Sha1, std::less<>>::iterator ownerOf(std::string_view key) {
    if (const auto own = species_.find(key); own != species_.end()) {
      return own;
    }
    return key.ends_with(FinisherSuffix)
               ? species_.find(key.substr(0, key.size() - FinisherSuffix.size()))
               : species_.end();
  }

  // The species' name and stage, from its own row, or its finisher's effect.
  void noteText(const std::string& species, std::string_view key, const YamlNode& row) {
    if (key == species) {
      if (const YamlNode* name = row.find(SpeciesNameKey); name != nullptr && name->isScalar()) {
        told_[species].name = name->text();
      }
      if (const YamlNode* level = row.find(SpeciesLevelKey);
          level != nullptr && level->isScalar()) {
        const std::string_view digits = level->text();
        std::from_chars(digits.data(), digits.data() + digits.size(), told_[species].level);
      }
      return;
    }
    const YamlNode* effect = row.find(EffectKey);
    effects_.insert_or_assign(species, effect != nullptr && effect->isScalar()
                                           ? effect->text()
                                           : assets::contentAssetPath(key));
  }

  core::Result<void> addSpeciesFiles(const std::string& id, core::Sha1& hash) {
    for (const std::string_view leaf : SpeciesLeaves) {
      if (auto added = addAsset(hash, files_,
                                std::format("digimon/{}/{}", assets::contentAssetPath(id), leaf));
          !added) {
        return added;
      }
    }
    const auto effect = effects_.find(id);
    if (effect == effects_.end()) {
      return {};
    }
    for (const std::string_view leaf : EffectLeaves) {
      if (auto added = addAsset(hash, files_, std::format("effect/{}/{}", effect->second, leaf));
          !added) {
        return added;
      }
    }
    return {};
  }

  const ruleset::Ruleset& rules_;
  const assets::VirtualFileSystem& files_;
  core::Sha1 base_;
  std::map<std::string, core::Sha1, std::less<>> species_;
  std::map<std::string, net::ContentPrint, std::less<>> told_;
  // The effect of each installed species' finisher.
  std::map<std::string, std::string, std::less<>> effects_;
};

} // namespace

std::vector<std::string> installedSpecies(const assets::VirtualFileSystem& files) {
  std::vector<std::string> ids;
  for (const assets::SpeciesFileSet& set : assets::findSpeciesFiles(files)) {
    // The game's own packs come with its version.
    const bool installed = files.packs()[set.pack].origin != assets::PackOrigin::Engine;
    if (const auto id = species::SpeciesId::parse(set.folder); id && installed) {
      ids.push_back(id->contentId());
    }
  }
  std::ranges::sort(ids);
  return ids;
}

core::Result<OnlineContent> onlineContentOf(const ruleset::Ruleset& rules,
                                            const assets::VirtualFileSystem& files) {
  return ContentHasher{rules, files}.run();
}

std::optional<std::string> standInSpecies(const assets::DigimonTable& table,
                                          const net::ContentPrints& installed, std::int32_t level) {
  const std::int32_t stage = std::max(level, 1);
  const assets::DigimonRow* best = nullptr;
  for (const assets::DigimonRow& row : table.digimon) {
    if (row.boneCount <= 0 || row.level < 1 || row.level > stage || installed.contains(row.id)) {
      continue;
    }
    if (best == nullptr || row.level > best->level ||
        (row.level == best->level && row.index < best->index)) {
      best = &row;
    }
  }
  return best != nullptr ? std::optional{best->id} : std::nullopt;
}

} // namespace dwe::session
