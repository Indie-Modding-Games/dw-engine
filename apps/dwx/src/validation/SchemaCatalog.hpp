#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <JsonSchema.hpp>

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// The schemas of the schema folder, each compiled the first time a check asks for it.
class SchemaCatalog {
public:
  SchemaCatalog(const assets::FileSystem& fileSystem, std::filesystem::path folder,
                ValidationLog& log)
      : fileSystem_(&fileSystem), folder_(std::move(folder)), log_(&log) {}

  // The schema of that name; nullptr when it cannot be used, after reporting why against the
  // manifest that asked for it.
  const core::JsonSchema* find(std::string_view name, const std::string& manifest);

private:
  // A schema of the schema folder, or why it cannot be used.
  struct LoadedSchema {
    std::optional<core::JsonSchema> schema;
    std::string error;
  };

  const LoadedSchema& load(std::string_view name);
  [[nodiscard]] core::Result<core::JsonSchema> compile(std::string_view name) const;

  const assets::FileSystem* fileSystem_;
  std::filesystem::path folder_;
  ValidationLog* log_;
  std::map<std::string, LoadedSchema, std::less<>> schemas_;
  std::set<std::pair<std::string, std::string>> reported_;
};

} // namespace dwe::dwx::validation
