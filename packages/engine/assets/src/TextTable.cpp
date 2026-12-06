#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <TextTable.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "messages.hpp"
#include "text/TextKeys.hpp"

namespace dwe::assets {
namespace {

using core::YamlNode;
using text::isEntryKey;
using text::isKeySegment;
using text::tableIdText;

constexpr char KeySeparator = TextKeySeparator;
constexpr char PlaceholderOpen = '{';
constexpr char PlaceholderClose = '}';
constexpr std::string_view SourceKey = "source";
constexpr std::string_view StringsKey = "strings";

std::string joinKey(std::string_view prefix, std::string_view segment) {
  return std::format("{}{}{}", prefix, KeySeparator, segment);
}

void readText(YamlReader& reader, const YamlNode& node, std::string key, TextTable& table) {
  if (!node.isScalar() || YamlReader::isNull(node)) {
    reader.fail(node, messages::NotText);
    return;
  }
  std::string text = reader.text(node);
  if (auto placeholders = placeholdersOf(text); !placeholders) {
    reader.fail(node, placeholders.error().message);
  }
  table.insert_or_assign(std::move(key), std::move(text));
}

void readFlatTable(YamlReader& reader, const YamlNode& root, std::string_view name,
                   TextTable& table) {
  for (const core::YamlEntry& entry : root.entries()) {
    if (!isEntryKey(entry.key)) {
      reader.fail(entry.value, std::format(messages::BadKey, entry.key));
      continue;
    }
    readText(reader, entry.value, joinKey(name, entry.key), table);
  }
}

// The format dwx extract wrote before the flat one: `source` and `strings`, blocks of lists of
// strings or nulls.
bool isListedGameTable(const YamlNode& root) {
  const YamlNode* strings = root.find(StringsKey);
  return root.find(SourceKey) != nullptr && strings != nullptr && strings->isMapping();
}

void readListedGameTable(YamlReader& reader, const YamlNode& root, std::string_view source,
                         TextTable& table) {
  if (!reader.expectKeys(root, messages::GameTableWhat, {SourceKey, StringsKey})) {
    return;
  }
  for (const core::YamlEntry& block : reader.field(root, StringsKey).entries()) {
    if (!isKeySegment(block.key)) {
      reader.fail(block.value, std::format(messages::BadKey, block.key));
      continue;
    }
    const auto strings = reader.sequence(block.value, messages::StringsWhat);
    for (std::size_t slot = 0; slot < strings.size(); ++slot) {
      if (!YamlReader::isNull(strings[slot])) {
        readText(reader, strings[slot], joinKey(source, gameTextEntryKey(block.key, slot)), table);
      }
    }
  }
}

} // namespace

core::Result<TextTable> readTextTable(const VirtualFileSystem& fileSystem, const AssetId& id,
                                      const TextTableName& name) {
  TextTable merged;
  for (const AssetSource& source : fileSystem.sources(id)) {
    const auto pack =
        std::ranges::find(fileSystem.packs(), source.packId,
                          [](const MountedPack& mounted) { return mounted.manifest.id; });
    if (pack == fileSystem.packs().end()) {
      return core::fail(std::format(messages::NoPackOfFile, pathText(source.file), source.packId));
    }
    auto bytes = pack->fileSystem->readFile(source.file);
    if (!bytes) {
      return core::fail(
          std::format(messages::InFile, pathText(source.file), bytes.error().message));
    }
    auto texts = parseTextTable(
        name, std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    if (!texts) {
      return core::fail(
          std::format(messages::InFile, pathText(source.file), texts.error().message));
    }
    for (auto& [key, text] : *texts) {
      merged.insert_or_assign(key, std::move(text));
    }
  }
  return merged;
}

std::optional<TextTableName> textTableOf(const AssetId& id) {
  const std::string& text = id.str();
  const std::size_t first = text.find('/');
  const std::size_t second =
      first == std::string::npos ? std::string::npos : text.find('/', first + 1);
  if (second == std::string::npos || text.find('/', second + 1) != std::string::npos) {
    return std::nullopt;
  }
  const std::string_view folder = std::string_view{text}.substr(0, first);
  TextTableName name{.kind = TextTableKind::Engine,
                     .language = text.substr(first + 1, second - first - 1),
                     .name = text.substr(second + 1)};
  if (folder == GameTextFolder) {
    name.kind = TextTableKind::Game;
  } else if (folder != EngineTextFolder) {
    return std::nullopt;
  }
  return name;
}

std::string gameTextEntryKey(std::string_view block, std::size_t slot) {
  return std::format("{}{}{:0{}}", block, KeySeparator, slot, GameTextSlotDigits);
}

core::Result<TextTable> parseTextTable(const TextTableName& name, std::string_view yaml) {
  const std::string context = std::format(messages::TableContext, tableIdText(name));
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return core::fail(std::format("{}: {}", context, tree.error().message));
  }
  YamlReader reader;
  TextTable table;
  if (!tree->isMapping()) {
    reader.fail(*tree, messages::NotMapping);
  } else if (name.kind == TextTableKind::Game && isListedGameTable(*tree)) {
    readListedGameTable(reader, *tree, name.name, table);
  } else {
    readFlatTable(reader, *tree, name.name, table);
  }
  return reader.finish(std::move(table), context);
}

std::optional<PluralPlaceholder> pluralPlaceholderOf(std::string_view placeholder) {
  const std::size_t colon = placeholder.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return std::nullopt;
  }
  std::string_view forms = placeholder.substr(colon + 1);
  if (forms.find('|') == std::string_view::npos) {
    return std::nullopt;
  }
  PluralPlaceholder plural{.count = placeholder.substr(0, colon)};
  while (true) {
    if (plural.formCount == PluralPlaceholder::MaxForms) {
      return std::nullopt;
    }
    const std::size_t bar = forms.find('|');
    plural.forms.at(plural.formCount++) = forms.substr(0, bar);
    if (bar == std::string_view::npos) {
      return plural;
    }
    forms.remove_prefix(bar + 1);
  }
}

core::Result<std::vector<std::string>> placeholdersOf(std::string_view text) {
  std::set<std::string, std::less<>> found;
  std::size_t at = 0;
  while (at < text.size()) {
    const char c = text[at];
    const bool doubled = at + 1 < text.size() && text[at + 1] == c;
    if ((c == PlaceholderOpen || c == PlaceholderClose) && doubled) {
      at += 2;
      continue;
    }
    if (c == PlaceholderClose) {
      return core::fail(std::format(messages::LoneClosingBrace, at));
    }
    if (c != PlaceholderOpen) {
      ++at;
      continue;
    }
    const std::size_t close = text.find(PlaceholderClose, at + 1);
    if (close == std::string_view::npos) {
      return core::fail(std::format(messages::UnclosedPlaceholder, at));
    }
    const std::string_view placeholder = text.substr(at + 1, close - at - 1);
    const std::optional<PluralPlaceholder> plural = pluralPlaceholderOf(placeholder);
    found.emplace(plural ? plural->count : placeholder);
    at = close + 1;
  }
  return std::vector<std::string>{std::make_move_iterator(found.begin()),
                                  std::make_move_iterator(found.end())};
}

} // namespace dwe::assets
