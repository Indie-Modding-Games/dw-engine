#include <JsonSchema.hpp>

#include <memory>
#include <utility>

#include "schema/SchemaChecker.hpp"
#include "schema/SchemaCompiler.hpp"

namespace dwe::core {

struct JsonSchema::Compiled {
  CompiledSchema schema;
};

Result<JsonSchema> JsonSchema::compile(const YamlNode& schema,
                                       std::span<const std::string_view> annotationKeywords) {
  auto compiled = SchemaCompiler{schema, annotationKeywords}.compile();
  if (!compiled) {
    return std::unexpected{compiled.error()};
  }
  return JsonSchema{std::make_unique<Compiled>(Compiled{.schema = std::move(*compiled)})};
}

JsonSchema::JsonSchema(std::unique_ptr<Compiled> compiled) : compiled_(std::move(compiled)) {}
JsonSchema::JsonSchema(JsonSchema&&) noexcept = default;
JsonSchema& JsonSchema::operator=(JsonSchema&&) noexcept = default;
JsonSchema::~JsonSchema() = default;

SchemaReport JsonSchema::check(const YamlNode& document) const {
  SchemaChecker checker{compiled_->schema};
  checker.check(document, 0, "$");
  return checker.takeReport();
}

} // namespace dwe::core
