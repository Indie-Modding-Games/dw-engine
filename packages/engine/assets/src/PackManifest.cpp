#include <AssetId.hpp>
#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <CoreYaml.hpp>
#include <PackManifest.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::size_t MaxPackIdLength = 64;

// What follows the major version in an API requirement: any minor version and patch.
constexpr char VersionSeparator = '.';

// The minor part of an API requirement that takes any minor version: `1.x`.
constexpr std::string_view AnyMinorVersion = "x";

// The versions an error message suggests.
constexpr std::uint32_t ExampleApiMajor = 1;
constexpr std::uint32_t ExampleApiMinor = 2;

constexpr std::array<std::pair<std::string_view, Layer>, 4> LayerNames = {{
    {"base", Layer::Base},
    {"remaster", Layer::Remaster},
    {"mods", Layer::Mods},
    {"user", Layer::User},
}};

// Reads a whole decimal number; leading zeros are refused, as semver does.
template <typename T>
std::optional<T> parseNumber(std::string_view text) {
  if (text.size() > 1 && text.front() == '0') {
    return std::nullopt;
  }
  return core::wholeNumber<T>(text);
}

core::Result<std::string> readText(const YamlNode& node, std::string_view key) {
  if (!node.isScalar()) {
    return core::failAt(node, std::format("'{}' must be a single value", key));
  }
  return node.text();
}

// A name or description: one text, or one per language (LocalizedText).
core::Result<LocalizedText> readPeopleText(const YamlNode& node, std::string_view key) {
  YamlReader reader;
  LocalizedText text = readLocalizedText(reader, node);
  return reader.finish(std::move(text), std::format("'{}'", key));
}

core::Result<Version> readVersion(const YamlNode& node, std::string_view key) {
  auto text = readText(node, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto version = parseVersion(*text);
  if (!version) {
    return core::failAt(node, version.error().message);
  }
  return *version;
}

core::Result<ApiRequirement> readApiRequirement(const YamlNode& node, std::string_view key) {
  auto text = readText(node, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto requirement = parseApiRequirement(*text);
  if (!requirement) {
    return core::failAt(node, requirement.error().message);
  }
  return *requirement;
}

core::Result<std::string> readPackId(const YamlNode& node, std::string_view key) {
  auto id = readText(node, key);
  if (!id) {
    return id;
  }
  if (auto checked = checkPackId(*id); !checked) {
    return core::failAt(node, checked.error().message);
  }
  return id;
}

core::Result<PackDependency> readDependency(const YamlNode& node) {
  if (!node.isMapping()) {
    return core::failAt(node, "a dependency must be a mapping with 'id' and 'min_version'");
  }
  PackDependency dependency;
  bool hasId = false;
  bool hasMinVersion = false;
  for (const core::YamlEntry& entry : node.entries()) {
    if (entry.key == "id") {
      auto id = readPackId(entry.value, entry.key);
      if (!id) {
        return std::unexpected{id.error()};
      }
      dependency.id = std::move(*id);
      hasId = true;
    } else if (entry.key == "min_version") {
      auto version = readVersion(entry.value, entry.key);
      if (!version) {
        return std::unexpected{version.error()};
      }
      dependency.minVersion = *version;
      hasMinVersion = true;
    } else {
      return core::failAt(entry.value, std::format("unknown dependency key '{}'", entry.key));
    }
  }
  if (!hasId || !hasMinVersion) {
    return core::failAt(node, "a dependency needs 'id' and 'min_version'");
  }
  return dependency;
}

core::Result<std::vector<PackDependency>> readDependencies(const YamlNode& node,
                                                           std::string_view packId) {
  if (!node.isSequence()) {
    return core::failAt(node, "'dependencies' must be a list");
  }
  std::vector<PackDependency> dependencies;
  for (const YamlNode& item : node.items()) {
    auto dependency = readDependency(item);
    if (!dependency) {
      return std::unexpected{dependency.error()};
    }
    if (dependency->id == packId) {
      return core::failAt(item, "a pack cannot depend on itself");
    }
    for (const PackDependency& other : dependencies) {
      if (other.id == dependency->id) {
        return core::failAt(item, std::format("pack '{}' is listed twice", other.id));
      }
    }
    dependencies.push_back(std::move(*dependency));
  }
  return dependencies;
}

// `schemas`: a mapping from schema names to lists of id patterns.
core::Result<std::vector<SchemaRule>> readSchemaRules(const YamlNode& node) {
  if (!node.isMapping()) {
    return core::failAt(node,
                        "'schemas' must be a mapping from schema names to lists of id patterns");
  }
  std::vector<SchemaRule> rules;
  for (const core::YamlEntry& entry : node.entries()) {
    if (auto name = checkSchemaName(entry.key); !name) {
      return core::failAt(entry.value, name.error().message);
    }
    if (!entry.value.isSequence() || entry.value.items().empty()) {
      return core::failAt(entry.value,
                          std::format("schema '{}' needs a list of id patterns", entry.key));
    }
    SchemaRule rule{.schema = entry.key, .ids = {}};
    for (const YamlNode& item : entry.value.items()) {
      if (!item.isScalar()) {
        return core::failAt(item, "an id pattern must be a single value");
      }
      if (auto pattern = checkIdPattern(item.text()); !pattern) {
        return core::failAt(item, pattern.error().message);
      }
      rule.ids.push_back(item.text());
    }
    rules.push_back(std::move(rule));
  }
  return rules;
}

core::Result<bool> readFlag(const YamlNode& value, std::string_view key) {
  auto text = readText(value, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  if (*text != "true" && *text != "false") {
    return core::failAt(value, std::format("{} '{}' is not true or false", key, *text));
  }
  return *text == "true";
}

// The keys a manifest must have, as they are read, and where its dependencies are.
struct ManifestKeys {
  bool id = false;
  bool version = false;
  bool layer = false;
  const YamlNode* dependencies = nullptr;
};

// The keys for people: the texts in one language or several, and the license's file. False for any
// other key.
core::Result<bool> readPeopleEntry(const core::YamlEntry& entry, PackManifest& manifest) {
  const YamlNode& value = entry.value;
  if (entry.key == "license") {
    auto file = readText(value, entry.key);
    if (!file) {
      return std::unexpected{file.error()};
    }
    if (auto id = assetIdOfFile(*file); !id) {
      return core::failAt(value, std::format("license: {}", id.error().message));
    }
    manifest.license = *file;
    return true;
  }
  LocalizedText* text = entry.key == "name"          ? &manifest.name
                        : entry.key == "description" ? &manifest.description
                        : entry.key == "credits"     ? &manifest.credits
                                                     : nullptr;
  if (text == nullptr) {
    return false;
  }
  auto read = readPeopleText(value, entry.key);
  if (!read) {
    return std::unexpected{read.error()};
  }
  *text = std::move(*read);
  return true;
}

core::Result<void> readManifestEntry(const core::YamlEntry& entry, PackManifest& manifest,
                                     ManifestKeys& seen) {
  const YamlNode& value = entry.value;
  auto people = readPeopleEntry(entry, manifest);
  if (!people || *people) {
    return people.transform([](bool) {});
  }
  if (entry.key == "id") {
    auto id = readPackId(value, entry.key);
    if (!id) {
      return std::unexpected{id.error()};
    }
    manifest.id = std::move(*id);
    seen.id = true;
  } else if (entry.key == "version") {
    auto version = readVersion(value, entry.key);
    if (!version) {
      return std::unexpected{version.error()};
    }
    manifest.version = *version;
    seen.version = true;
  } else if (entry.key == "layer") {
    auto name = readText(value, entry.key);
    if (!name) {
      return std::unexpected{name.error()};
    }
    const auto layer = parseLayer(*name);
    if (!layer) {
      return core::failAt(
          value, std::format("unknown layer '{}': use base, remaster, mods or user", *name));
    }
    manifest.layer = *layer;
    seen.layer = true;
  } else if (entry.key == "priority") {
    auto number = readText(value, entry.key);
    if (!number) {
      return std::unexpected{number.error()};
    }
    const auto priority = parseNumber<std::int32_t>(*number);
    if (!priority) {
      return core::failAt(value, std::format("priority '{}' is not a whole number", *number));
    }
    manifest.priority = *priority;
  } else if (entry.key == "api") {
    auto requirement = readApiRequirement(value, entry.key);
    if (!requirement) {
      return std::unexpected{requirement.error()};
    }
    manifest.api = *requirement;
  } else if (entry.key == "style") {
    auto style = readText(value, entry.key);
    if (!style) {
      return std::unexpected{style.error()};
    }
    if (*style != MapArtStyle) {
      return core::failAt(value, std::format("unknown style '{}': use {}", *style, MapArtStyle));
    }
    manifest.style = std::move(*style);
  } else if (entry.key == "expansion") {
    auto expansion = readFlag(value, entry.key);
    if (!expansion) {
      return std::unexpected{expansion.error()};
    }
    manifest.expansion = *expansion;
  } else if (entry.key == "dependencies") {
    seen.dependencies = &value;
  } else if (entry.key == "schemas") {
    auto rules = readSchemaRules(value);
    if (!rules) {
      return std::unexpected{rules.error()};
    }
    manifest.schemas = std::move(*rules);
  } else {
    return core::failAt(value, std::format("unknown key '{}'", entry.key));
  }
  return {};
}

} // namespace

core::Result<void> checkSchemaName(std::string_view name) {
  const auto isNameCharacter = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  };
  if (name.empty() || name.size() > MaxPackIdLength ||
      !std::ranges::all_of(name, isNameCharacter)) {
    return core::fail(
        std::format("schema name '{}' must have 1 to {} characters of a-z, 0-9 and '_'", name,
                    MaxPackIdLength));
  }
  return {};
}

core::Result<Version> parseVersion(std::string_view text) {
  const std::size_t firstDot = text.find('.');
  const std::size_t secondDot =
      firstDot == std::string_view::npos ? firstDot : text.find('.', firstDot + 1);
  if (secondDot == std::string_view::npos) {
    return core::fail(std::format("version '{}' is not MAJOR.MINOR.PATCH", text));
  }
  const auto major = parseNumber<std::uint32_t>(text.substr(0, firstDot));
  const auto minor =
      parseNumber<std::uint32_t>(text.substr(firstDot + 1, secondDot - firstDot - 1));
  const auto patch = parseNumber<std::uint32_t>(text.substr(secondDot + 1));
  if (!major || !minor || !patch) {
    return core::fail(std::format("version '{}' is not MAJOR.MINOR.PATCH", text));
  }
  return Version{.major = *major, .minor = *minor, .patch = *patch};
}

std::string formatVersion(const Version& version) {
  return std::format("{}.{}.{}", version.major, version.minor, version.patch);
}

core::Result<ApiRequirement> parseApiRequirement(std::string_view text) {
  const std::size_t dot = text.find(VersionSeparator);
  const auto major = dot != std::string_view::npos ? parseNumber<std::uint32_t>(text.substr(0, dot))
                                                   : std::nullopt;
  const std::string_view minorText =
      dot != std::string_view::npos ? text.substr(dot + 1) : std::string_view{};
  const auto minor =
      minorText == AnyMinorVersion ? std::nullopt : parseNumber<std::uint32_t>(minorText);
  if (!major || (minorText != AnyMinorVersion && !minor)) {
    return core::fail(core::formatMessage(messages::BadApiRequirement, text, ExampleApiMajor,
                                          ExampleApiMajor, ExampleApiMinor));
  }
  return ApiRequirement{.major = *major, .minimumMinor = minor};
}

std::string formatApiRequirement(const ApiRequirement& requirement) {
  if (requirement.minimumMinor) {
    return std::format("{}{}{}", requirement.major, VersionSeparator, *requirement.minimumMinor);
  }
  return std::format("{}{}{}", requirement.major, VersionSeparator, AnyMinorVersion);
}

std::optional<Layer> parseLayer(std::string_view name) {
  for (const auto& [text, layer] : LayerNames) {
    if (text == name) {
      return layer;
    }
  }
  return std::nullopt;
}

std::string_view layerName(Layer layer) {
  for (const auto& [text, value] : LayerNames) {
    if (value == layer) {
      return text;
    }
  }
  return "unknown";
}

std::string_view originName(PackOrigin origin) {
  return origin == PackOrigin::Engine ? "an engine pack" : "a mod";
}

bool isEngineLayer(Layer layer) {
  return layer == Layer::Base || layer == Layer::Remaster;
}

bool hasBaseRights(PackOrigin origin, Layer layer) {
  return origin == PackOrigin::Engine && layer == Layer::Base;
}

core::Result<void> checkModLayer(const PackManifest& manifest) {
  if (isEngineLayer(manifest.layer)) {
    return core::fail(
        core::formatMessage(messages::ModInEngineLayer, manifest.id, layerName(manifest.layer)));
  }
  return {};
}

core::Result<void> checkPackId(std::string_view id) {
  if (id.empty() || id.size() > MaxPackIdLength) {
    return core::fail(
        std::format("pack id '{}' must have 1 to {} characters", id, MaxPackIdLength));
  }
  const auto isIdCharacter = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  };
  if (!std::ranges::all_of(id, isIdCharacter)) {
    return core::fail(std::format("pack id '{}' may only use a-z, 0-9 and '_'", id));
  }
  return {};
}

core::Result<PackManifest> parsePackManifest(std::string_view text) {
  auto root = core::parseYaml(text);
  if (!root) {
    return std::unexpected{root.error()};
  }
  if (!root->isMapping()) {
    return core::failAt(*root, "a manifest must be a mapping");
  }
  PackManifest manifest;
  ManifestKeys seen;
  for (const core::YamlEntry& entry : root->entries()) {
    if (auto read = readManifestEntry(entry, manifest, seen); !read) {
      return std::unexpected{read.error()};
    }
  }
  if (!seen.id || !seen.version || !seen.layer) {
    return core::failAt(*root, "a manifest needs 'id', 'version' and 'layer'");
  }
  if (seen.dependencies != nullptr) {
    auto list = readDependencies(*seen.dependencies, manifest.id);
    if (!list) {
      return std::unexpected{list.error()};
    }
    manifest.dependencies = std::move(*list);
  }
  return manifest;
}

} // namespace dwe::assets
