#include <AssetsReadById.hpp>
#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <CoreYaml.hpp>
#include <UiAddon.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "UiPlainName.hpp"
#include "messages.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t AddonMaxNameLength = 64;
constexpr std::size_t MaxVersionLength = 32;
constexpr std::size_t MaxBackendLength = 128;
constexpr std::size_t MaxDocuments = 128;

// A text shown to the player: one line, not empty, at most `most` bytes.
std::string shownText(assets::YamlReader& reader, const core::YamlNode& node, std::size_t most) {
  std::string text = reader.text(node);
  const bool oneLine = std::ranges::none_of(
      text, [](char c) { return static_cast<unsigned char>(c) < ' ' || c == '\x7f'; });
  if (reader.ok() && (text.empty() || text.size() > most || !oneLine)) {
    reader.fail(node, core::formatMessage(messages::BadUiAddonText, most));
  }
  return text;
}

// A document of the addon, relative to its folder.
std::optional<assets::AssetId> document(assets::YamlReader& reader, const core::YamlNode& node,
                                        std::string_view folder) {
  const std::string relative = reader.text(node);
  if (!reader.ok()) {
    return std::nullopt;
  }
  if (relative.starts_with('/') || relative.find("..") != std::string::npos) {
    reader.fail(node, messages::UiAddonDocumentOutside);
    return std::nullopt;
  }
  auto id = assets::AssetId::parse(std::string{folder} + "/" + relative);
  if (!id) {
    reader.fail(node, id.error().message);
    return std::nullopt;
  }
  return std::move(*id);
}

// "0.8" or "0.8.1": a missing patch is 0.
std::optional<UiApiVersion> version(std::string_view text) {
  const std::size_t first = text.find('.');
  if (first == std::string_view::npos) {
    return std::nullopt;
  }
  const std::size_t second = text.find('.', first + 1);
  const auto major = core::wholeNumber<std::uint32_t>(text.substr(0, first));
  const auto minor = core::wholeNumber<std::uint32_t>(text.substr(
      first + 1, second == std::string_view::npos ? std::string_view::npos : second - first - 1));
  const auto patch = second == std::string_view::npos
                         ? std::optional<std::uint32_t>{0}
                         : core::wholeNumber<std::uint32_t>(text.substr(second + 1));
  if (!major || !minor || !patch) {
    return std::nullopt;
  }
  return UiApiVersion{.major = *major, .minor = *minor, .patch = *patch};
}

} // namespace

core::Result<UiApiRange> parseUiApiRange(std::string_view text) {
  const auto bad = [&] { return core::fail(core::formatMessage(messages::BadUiApiRange, text)); };
  if (auto single = version(text)) {
    return UiApiRange{.minimum = *single,
                      .below = UiApiVersion{.major = single->major + 1, .minor = 0, .patch = 0}};
  }
  UiApiRange range{.minimum = {}, .below = {.major = UINT32_MAX, .minor = 0, .patch = 0}};
  bool lower = false;
  bool upper = false;
  std::size_t start = 0;
  while (start < text.size()) {
    std::size_t end = text.find(' ', start);
    if (end == std::string_view::npos) {
      end = text.size();
    }
    const std::string_view bound = text.substr(start, end - start);
    start = end + 1;
    if (bound.empty()) {
      continue;
    }
    if (bound.starts_with(">=") && !lower) {
      auto read = version(bound.substr(2));
      if (!read) {
        return bad();
      }
      range.minimum = *read;
      lower = true;
    } else if (bound.starts_with('<') && !bound.starts_with("<=") && !upper) {
      auto read = version(bound.substr(1));
      if (!read) {
        return bad();
      }
      range.below = *read;
      upper = true;
    } else {
      return bad();
    }
  }
  if (!lower && !upper) {
    return bad();
  }
  if (!(range.minimum < range.below)) {
    return core::fail(core::formatMessage(messages::EmptyUiApiRange, text));
  }
  return range;
}

namespace {

void readUiApi(assets::YamlReader& reader, const core::YamlNode& range, UiAddon& addon) {
  const std::string text = reader.text(range);
  if (!reader.ok()) {
    return;
  }
  if (auto read = parseUiApiRange(text)) {
    addon.uiApi = *read;
  } else {
    reader.fail(range, read.error().message);
  }
}

void readType(assets::YamlReader& reader, const core::YamlNode& type, UiAddon& addon) {
  if (const std::string text = reader.text(type); text == "ui") {
    addon.type = UiAddonType::Ui;
  } else if (text == "plugin") {
    addon.type = UiAddonType::Plugin;
  } else if (reader.ok()) {
    reader.fail(type, messages::BadUiAddonType);
  }
}

// The backend a whole UI asks for (Q6): a linked backend's name or a library file in its folder.
void readBackend(assets::YamlReader& reader, const core::YamlNode* backend, UiAddon& addon) {
  if (backend == nullptr) {
    return;
  }
  const std::string text = reader.text(*backend);
  if (!reader.ok()) {
    return;
  }
  if (text.empty() || text.size() > MaxBackendLength || text.starts_with('/') ||
      text.starts_with('\\') || text.find("..") != std::string::npos) {
    reader.fail(*backend, messages::UiAddonDocumentOutside);
    return;
  }
  addon.backend = text;
}

// The manifest and its two optional parts: a whole UI's screens or a plugin's documents.
struct AddonParts {
  const core::YamlNode& manifest;
  const core::YamlNode* screens = nullptr;
  const core::YamlNode* documents = nullptr;
};

// A whole UI's screens, each mapped to one of its documents.
void readUiScreens(assets::YamlReader& reader, const AddonParts& parts, UiAddon& addon) {
  if (parts.documents != nullptr) {
    reader.fail(*parts.documents,
                core::formatMessage(messages::UiAddonWrongPart, "ui", "documents"));
    return;
  }
  if (parts.screens == nullptr) {
    // A backend may draw screens of its own.
    if (addon.backend.empty()) {
      reader.fail(parts.manifest, messages::UiAddonNeedsScreens);
    }
    return;
  }
  const core::YamlNode& screens = *parts.screens;
  if (!screens.isMapping() || screens.entries().empty() ||
      screens.entries().size() > MaxDocuments) {
    reader.fail(screens, messages::UiAddonScreensNotMapping);
    return;
  }
  for (const core::YamlEntry& entry : screens.entries()) {
    if (!isPlainName(entry.key)) {
      reader.fail(entry.value, messages::BadUiAddonId);
    }
    if (auto id = document(reader, entry.value, addon.folder)) {
      addon.screens.insert_or_assign(entry.key, std::move(*id));
    }
  }
}

// A plugin's documents, shown over whichever UI is on.
void readPluginDocuments(assets::YamlReader& reader, const AddonParts& parts, UiAddon& addon) {
  if (parts.screens != nullptr) {
    reader.fail(*parts.screens,
                core::formatMessage(messages::UiAddonWrongPart, "plugin", "screens"));
    return;
  }
  if (parts.documents == nullptr) {
    reader.fail(parts.manifest, messages::UiAddonNeedsDocuments);
    return;
  }
  for (const core::YamlNode& node :
       reader.sequence(*parts.documents, messages::UiAddonDocumentsWhat)) {
    if (auto id = document(reader, node, addon.folder)) {
      addon.documents.push_back(std::move(*id));
    }
  }
  if (reader.ok() && (addon.documents.empty() || addon.documents.size() > MaxDocuments)) {
    reader.fail(*parts.documents, messages::UiAddonNeedsDocuments);
  }
}

} // namespace

core::Result<UiAddon> parseUiAddon(std::string_view yaml, std::string_view folder) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  assets::YamlReader reader;
  UiAddon addon;
  addon.folder = folder;
  reader.expectKeys(*tree, messages::UiAddonWhat, {"id", "name", "version", "ui_api", "type"},
                    {"screens", "documents", "backend"});
  addon.id = plainName(reader, reader.field(*tree, "id"), messages::BadUiAddonId);
  addon.name = shownText(reader, reader.field(*tree, "name"), AddonMaxNameLength);
  addon.version = shownText(reader, reader.field(*tree, "version"), MaxVersionLength);
  readUiApi(reader, reader.field(*tree, "ui_api"), addon);
  readType(reader, reader.field(*tree, "type"), addon);
  readBackend(reader, tree->find("backend"), addon);
  const AddonParts parts{
      .manifest = *tree, .screens = tree->find("screens"), .documents = tree->find("documents")};
  if (reader.ok() && addon.type == UiAddonType::Ui) {
    readUiScreens(reader, parts, addon);
  }
  if (reader.ok() && addon.type == UiAddonType::Plugin) {
    readPluginDocuments(reader, parts, addon);
  }
  return reader.finish(std::move(addon), messages::UiAddonContext);
}

core::Result<UiAddon> readUiAddon(const assets::VirtualFileSystem& files, std::string_view folder) {
  const auto text =
      assets::readDocumentText(files, std::string{folder} + "/" + std::string{UiAddonManifest});
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseUiAddon(*text, folder);
}

core::Result<void> checkUiApi(const UiAddon& addon) {
  if (!addon.uiApi.contains(CurrentUiApiVersion)) {
    return core::fail(core::formatMessage(messages::UiAddonWantsOtherApi, addon.id,
                                          uiApiRangeText(addon.uiApi),
                                          uiApiVersionText(CurrentUiApiVersion)));
  }
  return {};
}

core::Result<void> checkBackendUiApi(const dwe_ui_backend_info& backend,
                                     const dwe_ui_contract* contract) {
  const std::string_view name = backend.name != nullptr ? backend.name : "?";
  if ((backend.abi >> 16U) != DWE_UI_ABI_MAJOR) {
    return core::fail(
        core::formatMessage(messages::BackendOtherAbi, name, backend.abi >> 16U, DWE_UI_ABI_MAJOR));
  }
  const UiApiRange range{.minimum = {.major = backend.ui_api.minimum.major,
                                     .minor = backend.ui_api.minimum.minor,
                                     .patch = backend.ui_api.minimum.patch},
                         .below = {.major = backend.ui_api.below.major,
                                   .minor = backend.ui_api.below.minor,
                                   .patch = backend.ui_api.below.patch}};
  if (!range.contains(CurrentUiApiVersion)) {
    return core::fail(core::formatMessage(messages::BackendWantsOtherApi, name,
                                          uiApiRangeText(range),
                                          uiApiVersionText(CurrentUiApiVersion)));
  }
  const std::uint32_t hash = contract != nullptr ? contract->hash : 0U;
  if (backend.contract_hash != 0U && backend.contract_hash != hash) {
    return core::fail(core::formatMessage(messages::BackendOtherContract, name,
                                          std::format("{:08x}", backend.contract_hash),
                                          std::format("{:08x}", hash)));
  }
  return {};
}

std::string uiApiRangeText(const UiApiRange& range) {
  return std::format(">={} <{}", uiApiVersionText(range.minimum), uiApiVersionText(range.below));
}

std::vector<FoundUiAddon> findUiAddons(const assets::VirtualFileSystem& files) {
  std::vector<FoundUiAddon> found;
  const std::string prefix = std::string{UiAddonsFolder} + "/";
  const std::string manifest = "/" + std::string{UiAddonManifest};
  for (const assets::AssetId& id : files.ids()) {
    const std::string_view text = id.str();
    if (!text.starts_with(prefix) || !text.ends_with(manifest)) {
      continue;
    }
    const std::string_view name =
        text.substr(prefix.size(), text.size() - prefix.size() - manifest.size());
    if (name.empty() || name.find('/') != std::string_view::npos) {
      continue;
    }
    const std::string folder = prefix + std::string{name};
    core::Result<UiAddon> addon = readUiAddon(files, folder);
    if (addon && addon->id != name) {
      addon = core::fail(core::formatMessage(messages::UiAddonIdNotFolder, addon->id, name));
    }
    found.push_back(FoundUiAddon{.folder = folder, .addon = std::move(addon)});
  }
  std::ranges::sort(found, {}, &FoundUiAddon::folder);
  return found;
}

} // namespace dwe::ui
