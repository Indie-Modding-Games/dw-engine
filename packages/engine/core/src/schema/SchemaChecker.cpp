#include "schema/SchemaChecker.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>
#include <vector>

#include "schema/SchemaScalars.hpp"
#include "schema/SchemaTypes.hpp"

namespace dwe::core {

void SchemaChecker::check(const YamlNode& value, std::size_t index, const std::string& path) {
  const SchemaNode& schema = schema_->nodes[index];
  if (schema.applied.ref) {
    check(value, *schema.applied.ref, path);
  }
  if (schema.types != 0 && (typeOf(value) & schema.types) == 0) {
    problem(value, path,
            std::format("expected {}, found {}", typeMaskText(schema.types), nodeTypeName(value)));
    return;
  }
  if (schema.value.allowed &&
      std::ranges::none_of(*schema.value.allowed,
                           [&](const YamlNode& allowed) { return sameValue(value, allowed); })) {
    problem(value, path, "is not one of the allowed values");
  }
  if (schema.value.constant && !sameValue(value, *schema.value.constant)) {
    problem(value, path, "is not the required value");
  }
  checkApplicators(value, schema, path);
  if (value.isScalar()) {
    checkScalar(value, schema, path);
  } else if (value.isMapping()) {
    checkMapping(value, schema.object, path);
  } else {
    checkSequence(value, schema.array, path);
  }
}

// The value against a schema on its own: what it finds is not yet the document's.
SchemaReport SchemaChecker::checkAlone(const YamlNode& value, std::size_t index,
                                       const std::string& path) const {
  SchemaChecker alone{*schema_};
  alone.check(value, index, path);
  return alone.takeReport();
}

// anyOf, oneOf and not. The annotations of the schemas the value matches are the document's, as in
// draft 2020-12; a schema it does not match, or the one of not, gives none.
void SchemaChecker::checkApplicators(const YamlNode& value, const SchemaNode& schema,
                                     const std::string& path) {
  const Applicators& applied = schema.applied;
  const auto matching = [&](std::span<const std::size_t> schemas) {
    std::vector<SchemaReport> matched;
    for (const std::size_t index : schemas) {
      if (SchemaReport alone = checkAlone(value, index, path); alone.problems.empty()) {
        matched.push_back(std::move(alone));
      }
    }
    return matched;
  };
  const auto keep = [&](std::span<SchemaReport> matched) {
    for (SchemaReport& alone : matched) {
      std::ranges::move(alone.annotations, std::back_inserter(report_.annotations));
    }
  };
  if (!applied.anyOf.empty()) {
    std::vector<SchemaReport> matched = matching(applied.anyOf);
    if (matched.empty()) {
      problem(value, path,
              std::format("matches none of the {} schemas of anyOf", applied.anyOf.size()));
    }
    keep(matched);
  }
  if (!applied.oneOf.empty()) {
    std::vector<SchemaReport> matched = matching(applied.oneOf);
    if (matched.size() != 1) {
      problem(value, path,
              std::format("matches {} of the {} schemas of oneOf instead of exactly one",
                          matched.size(), applied.oneOf.size()));
    } else {
      keep(matched);
    }
  }
  if (applied.negated && checkAlone(value, *applied.negated, path).problems.empty()) {
    problem(value, path, "matches the schema of not");
  }
}

// A value checked against a $ref and against keywords next to it can break the same rule twice,
// such as a type both give; it is reported once.
void SchemaChecker::problem(const YamlNode& value, const std::string& path, std::string message) {
  const bool reported = std::ranges::any_of(report_.problems, [&](const SchemaProblem& known) {
    return known.line == value.line() && known.column == value.column() && known.path == path &&
           known.message == message;
  });
  if (!reported) {
    report_.problems.push_back({.path = path,
                                .line = value.line(),
                                .column = value.column(),
                                .message = std::move(message)});
  }
}

void SchemaChecker::checkScalar(const YamlNode& value, const SchemaNode& schema,
                                const std::string& path) {
  const ScalarType type = scalarType(value);
  if (isNumeric(type)) {
    checkNumber(value, schema.number, type, path);
  }
  if (type == ScalarType::String) {
    checkString(value, schema, path);
  }
}

void SchemaChecker::checkNumber(const YamlNode& value, const NumberRules& rules, ScalarType type,
                                const std::string& path) {
  const double number = numberValue(value, type);
  if (rules.minimum && number < *rules.minimum) {
    problem(value, path,
            std::format("{} is less than the minimum, {}", value.text(), *rules.minimum));
  }
  if (rules.maximum && number > *rules.maximum) {
    problem(value, path,
            std::format("{} is more than the maximum, {}", value.text(), *rules.maximum));
  }
  if (rules.exclusiveMinimum && number <= *rules.exclusiveMinimum) {
    problem(value, path,
            std::format("{} is not more than {}", value.text(), *rules.exclusiveMinimum));
  }
  if (rules.exclusiveMaximum && number >= *rules.exclusiveMaximum) {
    problem(value, path,
            std::format("{} is not less than {}", value.text(), *rules.exclusiveMaximum));
  }
}

void SchemaChecker::checkString(const YamlNode& value, const SchemaNode& schema,
                                const std::string& path) {
  const StringRules& rules = schema.string;
  // JSON Schema counts characters, not bytes: every UTF-8 byte but the continuation ones starts
  // one.
  const auto length = static_cast<std::size_t>(std::ranges::count_if(
      value.text(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; }));
  if (rules.minLength && length < *rules.minLength) {
    problem(value, path, std::format("has {} characters, fewer than {}", length, *rules.minLength));
  }
  if (rules.maxLength && length > *rules.maxLength) {
    problem(value, path, std::format("has {} characters, more than {}", length, *rules.maxLength));
  }
  if (rules.pattern && !schema_->patterns[*rules.pattern].search(value.text())) {
    problem(value, path,
            std::format("'{}' does not match the pattern {}", value.text(),
                        schema_->patterns[*rules.pattern].source()));
  }
  for (const auto& [keyword, annotation] : schema.annotations) {
    report_.annotations.push_back({.keyword = keyword,
                                   .annotation = annotation,
                                   .value = value.text(),
                                   .path = path,
                                   .line = value.line(),
                                   .column = value.column()});
  }
}

void SchemaChecker::checkMapping(const YamlNode& value, const ObjectRules& rules,
                                 const std::string& path) {
  if (rules.minProperties && value.entries().size() < *rules.minProperties) {
    problem(
        value, path,
        std::format("has {} keys, fewer than {}", value.entries().size(), *rules.minProperties));
  }
  if (rules.maxProperties && value.entries().size() > *rules.maxProperties) {
    problem(value, path,
            std::format("has {} keys, more than {}", value.entries().size(), *rules.maxProperties));
  }
  for (const YamlEntry& entry : value.entries()) {
    const std::string childPath = std::format("{}.{}", path, entry.key);
    if (rules.propertyNames) {
      checkKey(entry, *rules.propertyNames, childPath);
    }
    if (checkDescribedProperty(entry, rules, childPath)) {
      continue;
    }
    if (rules.additional) {
      check(entry.value, *rules.additional, childPath);
    } else if (!rules.additionalAllowed) {
      problem(entry.value, path, std::format("the key '{}' is not allowed", entry.key));
    }
  }
  for (const std::string& key : rules.required) {
    if (value.find(key) == nullptr) {
      problem(value, path, std::format("the key '{}' is missing", key));
    }
  }
}

// Checks a property against the schemas that describe its key: its entry in properties and, as in
// draft 2020-12, every entry of patternProperties whose pattern matches the key. Whether any did;
// additionalProperties takes the rest.
bool SchemaChecker::checkDescribedProperty(const YamlEntry& entry, const ObjectRules& rules,
                                           const std::string& path) {
  bool described = false;
  const auto property =
      std::ranges::find(rules.properties, entry.key, &std::pair<std::string, std::size_t>::first);
  if (property != rules.properties.end()) {
    check(entry.value, property->second, path);
    described = true;
  }
  for (const auto& [pattern, child] : rules.patternProperties) {
    if (schema_->patterns[pattern].search(entry.key)) {
      check(entry.value, child, path);
      described = true;
    }
  }
  return described;
}

// A key checked as the string it is, with its problems placed at its value (keys keep no position).
void SchemaChecker::checkKey(const YamlEntry& entry, std::size_t schema, const std::string& path) {
  const std::size_t before = report_.problems.size();
  check(YamlNode::scalar(entry.key, YamlNode::ScalarStyle::Quoted), schema, path);
  for (std::size_t i = before; i < report_.problems.size(); ++i) {
    report_.problems[i].line = entry.value.line();
    report_.problems[i].column = entry.value.column();
    report_.problems[i].message = std::format("the key: {}", report_.problems[i].message);
  }
}

void SchemaChecker::checkSequence(const YamlNode& value, const ArrayRules& rules,
                                  const std::string& path) {
  const std::size_t count = value.items().size();
  if (rules.minItems && count < *rules.minItems) {
    problem(value, path, std::format("has {} items, fewer than {}", count, *rules.minItems));
  }
  if (rules.maxItems && count > *rules.maxItems) {
    problem(value, path, std::format("has {} items, more than {}", count, *rules.maxItems));
  }
  if (rules.uniqueItems) {
    checkUnique(value, path);
  }
  if (rules.items) {
    for (std::size_t i = 0; i < count; ++i) {
      check(value.items()[i], *rules.items, std::format("{}[{}]", path, i));
    }
  }
}

// uniqueItems: the first item that equals an earlier one.
void SchemaChecker::checkUnique(const YamlNode& value, const std::string& path) {
  const std::span<const YamlNode> items = value.items();
  for (std::size_t i = 1; i < items.size(); ++i) {
    for (std::size_t j = 0; j < i; ++j) {
      if (sameValue(items[i], items[j])) {
        problem(items[i], std::format("{}[{}]", path, i),
                std::format("is the same as item {}, and the items must be unique", j));
        return;
      }
    }
  }
}

} // namespace dwe::core
