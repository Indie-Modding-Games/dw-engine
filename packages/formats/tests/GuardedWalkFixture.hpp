#pragma once

// Scripts built from their bytes, decoded, listed and structured, and what the guarded walk tests
// look up in its results.

#include <ScriptDisassembly.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "CheckedYaml.hpp"
#include "script/ScriptMapChanges.hpp"
#include "script_builder.hpp"

namespace guarded_walk_fixture {

using dwe::formats::script::BranchTerm;
using dwe::formats::script::ForgetTerm;
using dwe::formats::script::GuardTerm;
using dwe::formats::script::listingOf;
using dwe::formats::script::MapChange;
using dwe::formats::script::readScriptListing;
using dwe::formats::script::ScriptListing;
using dwe::formats::script::ScriptLookup;
using dwe::formats::script::StructuredScript;
using dwe::formats::script::WalkableScript;
using script_fixtures::ScriptBuilder;

inline constexpr std::uint16_t Section = 0x33;
inline constexpr std::uint16_t CodeStart = 8; // after one section and the 0xFFFF
inline constexpr unsigned NoSection = 0xFF;

// IF, its pad, then entries of {code, pad, u16}: a trigger test (code 0 set, 1 clear) and a
// goto_if_false.
inline void ifTriggerElseGoto(ScriptBuilder& script, unsigned trigger, bool clear,
                              unsigned target) {
  script.u8({0x19, 0x00, clear ? 0x01U : 0x00U, 0x00}).u16(trigger);
  script.u8({0x18, 0x00}).u16(target);
  script.u8({0x19, 0x00});
}

// IF variable == value, else go to `target` (the entry {code 0x08, pad, variable, value}).
inline void ifVariableElseGoto(ScriptBuilder& script, unsigned variable, unsigned value,
                               unsigned target) {
  script.u8({0x19, 0x00, 0x08, 0x00, variable, value});
  script.u8({0x18, 0x00}).u16(target);
  script.u8({0x19, 0x00});
}

inline void setVariable(ScriptBuilder& script, unsigned variable, unsigned value) {
  script.u8({0x1E, 0x00, variable, value});
}

inline void warpTo(ScriptBuilder& script, unsigned screen, unsigned exit) {
  script.u8({0x4B, screen, exit, NoSection});
}

inline void setTrigger(ScriptBuilder& script, unsigned trigger) {
  script.u8({0x1C, 0x00}).u16(trigger);
}

inline void unsetTrigger(ScriptBuilder& script, unsigned trigger) {
  script.u8({0x1D, 0x00}).u16(trigger);
}

inline void setScript(ScriptBuilder& script, unsigned id, unsigned map) {
  script.u8({0xFB, 0x00}).u16(id).u16(map);
}

inline void callRoutine(ScriptBuilder& script, unsigned routine) {
  script.u8({0x64, routine});
}

inline void giveItem(ScriptBuilder& script, unsigned item) {
  script.u8({0x28, 0x00, item, 1});
}

inline void setDigimon(ScriptBuilder& script, unsigned species, unsigned slot, bool autotalk) {
  script.u8({0x47, species, slot, autotalk ? 1U : 0U});
}

inline void endSection(ScriptBuilder& script) {
  script.u8({0xFE, 0x00});
}

// A script decoded, listed and structured.
struct Prepared {
  ScriptListing listing;
  StructuredScript structured;
};

// Ends the code with end_script, as every script does, and decodes it.
inline Prepared prepare(ScriptBuilder script) {
  script.u8({0xFF, 0x00});
  const auto disassembly = dwe::formats::script::disassembleScript(script.bytes());
  REQUIRE(disassembly.has_value());
  const std::string firstUnknown =
      disassembly->unknowns.empty() ? std::string{} : disassembly->unknowns.front();
  INFO(firstUnknown);
  REQUIRE(disassembly->unknowns.empty());
  Prepared prepared{.listing = listingOf(*disassembly), .structured = {}};
  auto structured = dwe::formats::script::structureScript(prepared.listing);
  REQUIRE(structured.has_value());
  prepared.structured = std::move(*structured);
  return prepared;
}

inline ScriptLookup lookupOf(const std::map<std::uint16_t, Prepared>& scripts) {
  return [&scripts](std::uint16_t id) -> std::optional<WalkableScript> {
    const auto found = scripts.find(id);
    if (found == scripts.end()) {
      return std::nullopt;
    }
    return WalkableScript{.listing = &found->second.listing,
                          .structured = &found->second.structured};
  };
}

inline const BranchTerm& branchOf(const GuardTerm& term) {
  REQUIRE(std::holds_alternative<BranchTerm>(term.decision));
  return std::get<BranchTerm>(term.decision);
}

inline const ForgetTerm& forgetOf(const GuardTerm& term) {
  REQUIRE(std::holds_alternative<ForgetTerm>(term.decision));
  return std::get<ForgetTerm>(term.decision);
}

inline const MapChange& changeTo(const std::vector<MapChange>& changes, std::int32_t screen) {
  const auto found = std::ranges::find(changes, std::optional{screen}, &MapChange::screen);
  REQUIRE(found != changes.end());
  return *found;
}

// The map changes of section Section of a script alone, as script 1.
inline std::vector<MapChange> changesOfAlone(ScriptBuilder script) {
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(std::move(script))}};
  return dwe::formats::script::findMapChanges(1, Section, lookupOf(scripts));
}

// The map changes of a script that sets `trigger`, calls `routine`, then warps to screen 3 if the
// trigger is set and to screen 4 if not.
inline std::vector<MapChange> changesAfterRoutine(unsigned trigger, unsigned routine) {
  ScriptBuilder script{{{Section, CodeStart}}};
  setTrigger(script, trigger);                               // 8
  callRoutine(script, routine);                              // 12
  ifTriggerElseGoto(script, trigger, false, CodeStart + 22); // 14..25: else go to 30
  warpTo(script, 3, 1);                                      // 26
  warpTo(script, 4, 2);                                      // 30
  return changesOfAlone(std::move(script));
}

// The change to `screen`, which must have `terms` guard terms.
inline const MapChange& changeWithTerms(const std::vector<MapChange>& changes, std::int32_t screen,
                                        std::size_t terms) {
  const MapChange& change = changeTo(changes, screen);
  REQUIRE(change.path.guard.terms.size() == terms);
  return change;
}

// MAPHEAD and the map's script, as `mapScriptId`.
inline std::map<std::uint16_t, Prepared>
withMapHead(ScriptBuilder mapHead, std::uint16_t mapScriptId, ScriptBuilder mapScript) {
  std::map<std::uint16_t, Prepared> scripts;
  scripts.emplace(dwe::formats::script::MapHeadScript, prepare(std::move(mapHead)));
  scripts.emplace(mapScriptId, prepare(std::move(mapScript)));
  return scripts;
}

// A map's script that only ends its enter section.
inline ScriptBuilder enterOnlyScript() {
  ScriptBuilder script{{{dwe::formats::script::EnterSection, 8}}};
  endSection(script);
  return script;
}

inline std::vector<dwe::formats::script::MapHeadSpawn>
spawnsOf(const std::map<std::uint16_t, Prepared>& scripts) {
  return dwe::formats::script::findMapHeadSpawns(lookupOf(scripts));
}

// Names only the map `named`.
inline dwe::formats::script::MapName onlyMapNamed(std::uint16_t named, std::string name) {
  return [named, name = std::move(name)](std::uint16_t map) -> std::optional<std::string> {
    return map == named ? std::optional{name} : std::nullopt;
  };
}

} // namespace guarded_walk_fixture
