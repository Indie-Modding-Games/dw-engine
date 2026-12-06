#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EfeAnalysis.hpp>
#include <EffectEfeFile.hpp>
#include <EffectEfeScript.hpp>
#include <EffectEfeYaml.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <vector>

#include "effect_fixtures.hpp"

// Decodes a synthetic slot the way the tools read a real one: header, scripts, then the analysis.
namespace dwe::formats::effect::testing {

template <typename T>
inline std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

struct Decoded {
  std::vector<std::byte> slot;
  EfeHeader header;
  EfeScripts scripts;
  EfeAnalysis analysis;
};

inline Decoded decodeSlot(const SlotParts& parts) {
  Decoded decoded{.slot = buildSlot(parts), .header = {}, .scripts = {}, .analysis = {}};
  const auto header = readEfeHeader(decoded.slot);
  REQUIRE_MESSAGE(header.has_value(), errorOf(header));
  decoded.header = *header;
  const auto payload = efePayload(decoded.slot, *header);
  const auto scripts = decodeEfeScripts(payload, *header);
  REQUIRE_MESSAGE(scripts.has_value(), errorOf(scripts));
  decoded.scripts = *scripts;
  const auto analysis = analyzeEfeScripts(payload, *header, *scripts);
  REQUIRE_MESSAGE(analysis.has_value(), errorOf(analysis));
  decoded.analysis = *analysis;
  return decoded;
}

// The slot's scripts as YAML text.
inline std::string slotYaml(const Decoded& decoded) {
  const auto payload = efePayload(decoded.slot, decoded.header);
  const auto text = dwe::core::emitYaml(
      efeScriptToYaml(payload, decoded.header, decoded.scripts, decoded.analysis));
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  return *text;
}

} // namespace dwe::formats::effect::testing
