#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "schema/SchemaNode.hpp"

namespace dwe::core {

// Turns the schema's tree into SchemaNodes. Node 0 is the root; $defs get their numbers before any
// $ref is read. The keyword readers call back into it for the schemas they hold.
class SchemaCompiler {
public:
  SchemaCompiler(const YamlNode& root, std::span<const std::string_view> annotationKeywords)
      : root_(&root), annotationKeywords_(annotationKeywords) {}

  Result<CompiledSchema> compile();

  // Compiles a schema held by a keyword as a node of its own; its index.
  Result<std::size_t> compileNew(const YamlNode& schema, const std::string& path);

  // Keeps a compiled pattern; its index.
  std::size_t addPattern(SchemaPattern pattern);

  // The node a $ref points to: the root for "#" or a definition.
  [[nodiscard]] Result<std::size_t> readReference(const YamlNode& value,
                                                  const std::string& path) const;

private:
  Result<void> compileDefinitions();
  Result<void> compileInto(std::size_t index, const YamlNode& schema, const std::string& path);
  Result<void> readKeyword(SchemaNode& node, const YamlEntry& entry, const std::string& schemaPath);
  Result<void> readAnnotation(SchemaNode& node, const YamlEntry& entry, const std::string& path);

  const YamlNode* root_;
  std::span<const std::string_view> annotationKeywords_;
  std::map<std::string, std::size_t, std::less<>> definitionIndexes_;
  std::vector<SchemaNode> nodes_;
  std::vector<SchemaPattern> patterns_;
};

} // namespace dwe::core
