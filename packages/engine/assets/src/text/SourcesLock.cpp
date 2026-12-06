#include <CoreSha1.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <TextTable.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "messages.hpp"
#include "text/TextKeys.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;
using text::isEntryKey;

constexpr std::string_view LockSourcesKey = "sources";
constexpr std::string_view LockKeptKey = "kept_english";
constexpr std::string_view LockKeptOriginalKey = "kept_original";
constexpr std::size_t HashDigits = 40;

void readKeptKeys(YamlReader& reader, const YamlNode& node,
                  std::set<std::string, std::less<>>& keys) {
  for (const YamlNode& kept : reader.sequence(node, messages::LockKeptWhat)) {
    std::string key = reader.text(kept);
    if (!isEntryKey(key)) {
      reader.fail(kept, std::format(messages::BadKey, key));
    }
    keys.insert(std::move(key));
  }
}

bool isHash(std::string_view text) {
  return text.size() == HashDigits && std::ranges::all_of(text, [](char c) {
           return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         });
}

std::string lockFileOf(const MountedPack& pack, std::string_view language) {
  return pathText(pack.root / GameTextFolder / language / SourcesLockFile);
}

// The strings of the original's text in a language: of the whole stack, or of one pack only.
TextTable gameTexts(const VirtualFileSystem& fileSystem, std::string_view language,
                    const MountedPack* onlyPack) {
  TextTable all;
  for (const AssetId& id : fileSystem.ids()) {
    const std::optional<TextTableName> name = textTableOf(id);
    if (!name || name->kind != TextTableKind::Game || name->language != language) {
      continue;
    }
    if (onlyPack == nullptr) {
      if (auto texts = readTextTable(fileSystem, id, *name)) {
        all.merge(*texts);
      }
      continue;
    }
    for (const AssetSource& source : fileSystem.sources(id)) {
      if (source.packId != onlyPack->manifest.id) {
        continue;
      }
      const auto bytes = onlyPack->fileSystem->readFile(source.file);
      if (!bytes) {
        continue;
      }
      if (auto texts =
              parseTextTable(*name, std::string_view{reinterpret_cast<const char*>(bytes->data()),
                                                     bytes->size()})) {
        all.merge(*texts);
      }
    }
  }
  return all;
}

// The languages with tables of the original's text, but English.
std::set<std::string, std::less<>> translatedLanguages(const VirtualFileSystem& fileSystem) {
  std::set<std::string, std::less<>> languages;
  for (const AssetId& id : fileSystem.ids()) {
    const std::optional<TextTableName> name = textTableOf(id);
    if (name && name->kind == TextTableKind::Game && name->language != ReferenceLanguage) {
      languages.insert(name->language);
    }
  }
  return languages;
}

} // namespace

core::Result<SourcesLock> parseSourcesLock(std::string_view yaml) {
  const std::string context = std::format(messages::LockContext, SourcesLockFile);
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return core::fail(std::format(messages::InFile, context, tree.error().message));
  }
  YamlReader reader;
  SourcesLock lock;
  if (reader.expectKeys(*tree, messages::LockWhat, {LockSourcesKey, LockKeptKey},
                        {LockKeptOriginalKey})) {
    const YamlNode& sources = reader.field(*tree, LockSourcesKey);
    const std::span<const core::YamlEntry> entries =
        sources.isMapping() ? sources.entries() : std::span<const core::YamlEntry>{};
    if (!sources.isMapping()) {
      reader.fail(sources, messages::NotMapping);
    }
    for (const core::YamlEntry& entry : entries) {
      if (!isEntryKey(entry.key)) {
        reader.fail(entry.value, std::format(messages::BadKey, entry.key));
      }
      std::string hash = reader.text(entry.value);
      if (!isHash(hash)) {
        reader.fail(entry.value, std::format(messages::BadHash, hash));
      }
      lock.sources.insert_or_assign(entry.key, std::move(hash));
    }
    readKeptKeys(reader, reader.field(*tree, LockKeptKey), lock.keptEnglish);
    if (const YamlNode* keptOriginal = tree->find(LockKeptOriginalKey)) {
      readKeptKeys(reader, *keptOriginal, lock.keptOriginal);
    }
  }
  return reader.finish(std::move(lock), context);
}

std::string sourceHash(std::string_view text) {
  return core::toHex(core::sha1(std::as_bytes(std::span{text})));
}

std::vector<std::string> compareSourcesLock(const SourcesLock& lock, const TextTable& english,
                                            const TextTable& translation) {
  std::multimap<std::string, std::string, std::less<>>
      problems; // by key, so they come out in key order
  const auto add = [&problems](std::string_view key, std::string message) {
    problems.emplace(std::string{key}, std::move(message));
  };
  for (const auto& [key, hash] : lock.sources) {
    const auto source = english.find(key);
    if (source == english.end()) {
      add(key, std::format(messages::NotInEnglish, key));
    } else if (const std::string now = sourceHash(source->second); now != hash) {
      add(key, std::format(messages::StaleTranslation, key, now));
    }
  }
  for (const auto* kept : {&lock.keptEnglish, &lock.keptOriginal}) {
    for (const std::string& key : *kept) {
      if (!english.contains(key)) {
        add(key, std::format(messages::NotInEnglish, key));
      } else if (translation.contains(key)) {
        add(key, std::format(messages::KeptAndTranslated, key));
      }
    }
  }
  for (const auto& [key, text] : translation) {
    // A kept key that is translated is reported above.
    const bool kept = lock.keptEnglish.contains(key) || lock.keptOriginal.contains(key);
    if (!lock.sources.contains(key) && !kept && english.contains(key)) {
      add(key, std::format(messages::UnhashedTranslation, key));
    }
  }
  std::vector<std::string> sorted;
  sorted.reserve(problems.size());
  for (auto& [key, message] : problems) {
    sorted.push_back(std::move(message));
  }
  return sorted;
}

std::vector<SourcesLockProblem> checkSourcesLocks(const VirtualFileSystem& fileSystem) {
  std::vector<SourcesLockProblem> problems;
  const std::set<std::string, std::less<>> languages = translatedLanguages(fileSystem);
  if (languages.empty()) {
    return problems;
  }
  const TextTable english = gameTexts(fileSystem, ReferenceLanguage, nullptr);
  for (const MountedPack& pack : fileSystem.packs()) {
    for (const std::string& language : languages) {
      const std::string file = lockFileOf(pack, language);
      const auto bytes =
          pack.fileSystem->readFile(pack.root / GameTextFolder / language / SourcesLockFile);
      if (!bytes) {
        continue; // a translation without a lock is not checked for stale strings
      }
      const auto lock = parseSourcesLock(
          std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
      if (!lock) {
        problems.push_back({.file = file, .message = lock.error().message});
        continue;
      }
      for (std::string& message :
           compareSourcesLock(*lock, english, gameTexts(fileSystem, language, &pack))) {
        problems.push_back({.file = file, .message = std::move(message)});
      }
    }
  }
  return problems;
}

} // namespace dwe::assets
