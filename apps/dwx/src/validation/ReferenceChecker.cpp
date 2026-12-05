#include "validation/ReferenceChecker.hpp"

#include <AssetsModel.hpp>
#include <FileSystem.hpp>

#include <format>
#include <string_view>

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view MetaSuffix = "_meta";

} // namespace

std::string ReferenceChecker::follow(const AssetReference& reference) {
  log_->countReference();
  const assets::AssetSource* target = stack_->resolve(reference.id);
  if (target == nullptr) {
    return std::format("names {}, which no pack has", reference.id.str());
  }
  if (!reference.extension.empty() && !isFileOfType(extensionOf(*target), reference.extension)) {
    return std::format("names a .{} file, but {} is {}", reference.extension, reference.id.str(),
                       assets::pathText(target->file));
  }
  return {};
}

void ReferenceChecker::checkModelFiles(const assets::AssetId& id,
                                       const assets::AssetSource& source) {
  const auto bytes = stack_->read(id);
  if (!bytes) {
    return;
  }
  const auto model = assets::readModel(*bytes);
  if (!model) {
    return; // checkContent reports it
  }
  const std::string file = assets::pathText(source.file);
  for (const std::string& uri : model->externalUris) {
    const auto reference = referenceOf("./{}", uri, id);
    if (!reference || reference->extension.empty()) {
      log_->add(file, 0, 0,
                std::format("the model uses '{}', which is not a file of the pack", uri));
      continue;
    }
    if (auto missing = follow(*reference); !missing.empty()) {
      log_->add(file, 0, 0, std::format("the model uses '{}', which {}", uri, missing));
    }
  }
}

void ReferenceChecker::checkMetadata(const assets::AssetId& id, const assets::AssetSource& source) {
  if (!id.str().ends_with(MetaSuffix)) {
    return;
  }
  const auto described = assets::AssetId::parse(
      std::string_view{id.str()}.substr(0, id.str().size() - MetaSuffix.size()));
  if (!described) {
    return;
  }
  log_->countReference();
  if (stack_->resolve(*described) == nullptr) {
    log_->add(assets::pathText(source.file), 0, 0,
              std::format("the metadata of {}, which no pack has", described->str()));
  }
}

} // namespace dwe::dwx::validation
