#pragma once

#include <CoreError.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "pattern/PatternProgram.hpp"

namespace dwe::core {

// The pattern keyword of a JSON Schema: the subset of ECMAScript patterns that JsonSchema
// documents. It runs as a Pike virtual machine, where every possible match advances in step over
// the text, so the time is linear in the text and nothing recurses.
class SchemaPattern {
public:
  // Compiles a pattern; anything outside the subset is an error.
  static Result<SchemaPattern> compile(std::string_view source);

  [[nodiscard]] const std::string& source() const { return source_; }

  // Whether the pattern matches anywhere in the text, as JSON Schema's pattern does.
  [[nodiscard]] bool search(std::string_view text) const;

private:
  std::string source_;
  std::vector<PatternInstruction> program_;
};

} // namespace dwe::core
