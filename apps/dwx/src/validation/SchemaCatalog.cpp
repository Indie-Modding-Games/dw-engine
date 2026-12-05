#include "validation/SchemaCatalog.hpp"

#include <CoreYaml.hpp>

#include <array>
#include <format>

#include "validate.hpp"
#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::array<std::string_view, 2> AnnotationKeywords = {AssetReferenceKeyword,
                                                                EntryReferenceKeyword};

} // namespace

const core::JsonSchema* SchemaCatalog::find(std::string_view name, const std::string& manifest) {
  const LoadedSchema& loaded = load(name);
  if (!loaded.schema) {
    if (reported_.emplace(manifest, std::string{name}).second) {
      log_->add(manifest, 0, 0, std::format("schema '{}' cannot be used: {}", name, loaded.error));
    }
    return nullptr;
  }
  return &*loaded.schema;
}

const SchemaCatalog::LoadedSchema& SchemaCatalog::load(std::string_view name) {
  auto found = schemas_.find(name);
  if (found == schemas_.end()) {
    auto compiled = compile(name);
    LoadedSchema loaded;
    if (compiled) {
      loaded.schema.emplace(std::move(*compiled));
    } else {
      loaded.error = compiled.error().message;
    }
    found = schemas_.emplace(std::string{name}, std::move(loaded)).first;
  }
  return found->second;
}

core::Result<core::JsonSchema> SchemaCatalog::compile(std::string_view name) const {
  const std::filesystem::path file = folder_ / std::format("{}.schema.json", name);
  const auto bytes = fileSystem_->readFile(file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto document = core::parseYaml(textOf(*bytes));
  if (!document) {
    return core::fail(std::format("{}: {}", assets::pathText(file), document.error().message));
  }
  auto compiled = core::JsonSchema::compile(*document, AnnotationKeywords);
  if (!compiled) {
    return core::fail(std::format("{}: {}", assets::pathText(file), compiled.error().message));
  }
  return compiled;
}

} // namespace dwe::dwx::validation
