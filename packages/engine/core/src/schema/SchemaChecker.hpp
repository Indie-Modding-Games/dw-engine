#pragma once

#include <JsonSchema.hpp>

#include <cstddef>
#include <span>
#include <string>

#include "schema/SchemaNode.hpp"

namespace dwe::core {

// Walks a document and its schema together.
class SchemaChecker {
public:
  explicit SchemaChecker(const CompiledSchema& schema) : schema_(&schema) {}

  SchemaReport takeReport() { return std::move(report_); }

  void check(const YamlNode& value, std::size_t index, const std::string& path);

private:
  [[nodiscard]] SchemaReport checkAlone(const YamlNode& value, std::size_t index,
                                        const std::string& path) const;
  void checkApplicators(const YamlNode& value, const SchemaNode& schema, const std::string& path);
  void problem(const YamlNode& value, const std::string& path, std::string message);
  void checkScalar(const YamlNode& value, const SchemaNode& schema, const std::string& path);
  void checkNumber(const YamlNode& value, const NumberRules& rules, ScalarType type,
                   const std::string& path);
  void checkString(const YamlNode& value, const SchemaNode& schema, const std::string& path);
  void checkMapping(const YamlNode& value, const ObjectRules& rules, const std::string& path);
  bool checkDescribedProperty(const YamlEntry& entry, const ObjectRules& rules,
                              const std::string& path);
  void checkKey(const YamlEntry& entry, std::size_t schema, const std::string& path);
  void checkSequence(const YamlNode& value, const ArrayRules& rules, const std::string& path);
  void checkUnique(const YamlNode& value, const std::string& path);

  const CompiledSchema* schema_;
  SchemaReport report_;
};

} // namespace dwe::core
