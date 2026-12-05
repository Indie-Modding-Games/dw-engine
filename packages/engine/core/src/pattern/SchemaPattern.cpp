#include "pattern/SchemaPattern.hpp"

#include <format>
#include <utility>

#include "pattern/PatternCompiler.hpp"
#include "pattern/PikeMachine.hpp"
#include "pattern/RegexParser.hpp"

namespace dwe::core {

Result<SchemaPattern> SchemaPattern::compile(std::string_view source) {
  if (source.size() > MaxPatternLength) {
    return fail(std::format("a pattern may have up to {} characters", MaxPatternLength));
  }
  const auto tree = parseRegex(source);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  auto program = compilePattern(*tree);
  if (!program) {
    return fail(std::format("pattern '{}' is too large", source));
  }
  SchemaPattern pattern;
  pattern.source_ = source;
  pattern.program_ = std::move(*program);
  return pattern;
}

bool SchemaPattern::search(std::string_view text) const {
  return pikeSearch(program_, text);
}

} // namespace dwe::core
