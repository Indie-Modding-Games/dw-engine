#include "validation/ContractChecker.hpp"

#include <FileSystem.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <span>
#include <system_error>

#include "asset_names.hpp"
#include "validation/AssetReference.hpp"

namespace dwe::dwx::validation {

namespace {

using core::YamlNode;
using Breach = std::function<void(std::string)>;

// Reads a decimal integer of a document that its schema already found to be one.
std::optional<std::int64_t> integerOf(const YamlNode& node) {
  if (!node.isScalar()) {
    return std::nullopt;
  }
  const std::string& text = node.text();
  std::int64_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

void checkJoints(const assets::ModelSummary& model, std::span<const YamlNode> parents,
                 const Breach& breach) {
  if (model.skins.empty()) {
    breach(std::format("it has no skin, the contract asks for {} joints", parents.size()));
    return;
  }
  const auto& joints = model.skins.front();
  if (joints.size() != parents.size()) {
    breach(std::format("its skin has {} joints, the contract asks for {}", joints.size(),
                       parents.size()));
    return;
  }
  for (std::size_t joint = 0; joint < joints.size(); ++joint) {
    if (const auto parent = integerOf(parents[joint]); parent != joints[joint]) {
      breach(std::format("joint {} has the parent {}, the contract says {}", joint, joints[joint],
                         parents[joint].text()));
      return;
    }
  }
}

void checkAnimations(const assets::ModelSummary& model, const YamlNode& animations,
                     const Breach& breach) {
  std::string missing;
  for (const YamlNode& animation : animations.items()) {
    if (std::ranges::find(model.animations, animation.text()) == model.animations.end()) {
      missing += std::format("{}{}", missing.empty() ? "" : ", ", animation.text());
    }
  }
  if (!missing.empty()) {
    breach(std::format("it lacks the animations {}", missing));
  }
}

} // namespace

void ContractChecker::checkExists(const assets::AssetId& id, const assets::AssetSource& source) {
  if (!assets::matchesIdPattern(names::ContractedModels, id)) {
    return;
  }
  const auto contract = assets::AssetId::parse(folderOf(id) + std::string{names::ContractLeaf});
  if (contract && stack_->resolve(*contract) == nullptr) {
    log_->add(assets::pathText(source.file), 0, 0,
              std::format("the model has no contract: {} is missing", contract->str()));
  }
}

void ContractChecker::check(const assets::AssetId& id, const std::string& file,
                            const YamlNode& contract) {
  const YamlNode* modelName = contract.find("model");
  const YamlNode* parentList = contract.find("joint_parents");
  const YamlNode* animations = contract.find("animations");
  if (modelName == nullptr || parentList == nullptr || animations == nullptr) {
    return; // the schema requires them
  }
  const auto model = modelOf(id, *modelName);
  if (!model) {
    return;
  }
  log_->countContract();
  const Breach breach = [&](std::string message) {
    log_->add(model->file, 0, 0, std::format("breaks its contract {}: {}", file, message));
  };
  checkJoints(model->summary, parentList->items(), breach);
  checkAnimations(model->summary, *animations, breach);
}

std::optional<ContractChecker::ContractedModel>
ContractChecker::modelOf(const assets::AssetId& contract, const YamlNode& modelName) const {
  const auto reference = referenceOf("./{}", modelName.text(), contract);
  if (!reference || stack_->resolve(reference->id) == nullptr) {
    return std::nullopt; // the reference check reports it
  }
  const auto bytes = stack_->read(reference->id);
  if (!bytes) {
    return std::nullopt; // checkContent reports it
  }
  auto model = assets::readModel(*bytes);
  if (!model) {
    return std::nullopt;
  }
  return ContractedModel{.summary = std::move(*model),
                         .file = assets::pathText(stack_->resolve(reference->id)->file)};
}

} // namespace dwe::dwx::validation
