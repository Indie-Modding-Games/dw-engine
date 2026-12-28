#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <string_view>

#include "schema_check.hpp"

using namespace dwe;

TEST_CASE("every schema uses only what the validator knows") {
  constexpr std::string_view Ending = ".schema.json";
  int read = 0;
  for (const auto& entry : std::filesystem::directory_iterator{DWE_SCHEMA_DIR}) {
    const std::string name = entry.path().filename().string();
    if (!name.ends_with(Ending)) {
      continue;
    }
    ++read;
    const auto text =
        core::parseYaml(formats::test::readSchemaText(name.substr(0, name.size() - Ending.size())));
    REQUIRE_MESSAGE(text.has_value(), name);
    const auto schema = core::JsonSchema::compile(*text, formats::test::AnnotationKeywords);
    CHECK_MESSAGE(schema.has_value(), name, ": ", schema ? "" : schema.error().message);
  }
  CHECK(read > 100);
}
