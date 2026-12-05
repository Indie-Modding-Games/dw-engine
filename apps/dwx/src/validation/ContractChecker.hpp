#pragma once

#include <AssetId.hpp>
#include <AssetsModel.hpp>
#include <CoreYaml.hpp>
#include <VirtualFileSystem.hpp>

#include <optional>
#include <string>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// The contracts of the models of names::ContractedModels.
class ContractChecker {
public:
  ContractChecker(const assets::VirtualFileSystem& stack, ValidationLog& log)
      : stack_(&stack), log_(&log) {}

  // A contracted model has its contract next to it.
  void checkExists(const assets::AssetId& id, const assets::AssetSource& source);

  // The model a contract names keeps the parents of its joints and has every animation it lists.
  void check(const assets::AssetId& id, const std::string& file, const core::YamlNode& contract);

private:
  // A model a contract names and the file it comes from.
  struct ContractedModel {
    assets::ModelSummary summary;
    std::string file;
  };

  // The model a contract names, when it is there and reads; the other checks report it otherwise.
  [[nodiscard]] std::optional<ContractedModel> modelOf(const assets::AssetId& contract,
                                                       const core::YamlNode& modelName) const;

  const assets::VirtualFileSystem* stack_;
  ValidationLog* log_;
};

} // namespace dwe::dwx::validation
