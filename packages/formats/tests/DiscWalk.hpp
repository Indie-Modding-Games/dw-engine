#pragma once

// Every event script of the user's disc decoded, listed and structured, and the map changes a walk
// of them finds, for the disc tests of the guarded walk.

#include <DiscImage.hpp>
#include <DiscIso9660.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptScnFile.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "script/ScriptMapChanges.hpp"

namespace disc_walk {

namespace disc = dwe::formats::disc;
namespace script = dwe::formats::script;

struct Walked {
  script::ScriptListing listing;
  script::StructuredScript structured;
};

// What identifies a map change, its guard aside.
using ChangeKey =
    std::tuple<std::uint16_t, std::size_t, std::optional<std::int32_t>, std::optional<std::int32_t>,
               std::optional<std::int32_t>, std::optional<std::int32_t>>;

inline ChangeKey keyOf(const script::MapChange& change) {
  return {change.path.place.script, change.path.place.instruction, change.screen, change.exit,
          change.arrivalSection,    change.screenVariable};
}

// The map changes of every section of a script the game can run.
inline std::vector<script::MapChange> changesOf(std::uint16_t id, const Walked& walked,
                                                const script::ScriptLookup& lookup,
                                                const script::WalkOptions& options) {
  std::vector<script::MapChange> changes;
  for (const script::ListingSection& section : walked.listing.runnableSections()) {
    auto found = script::findMapChanges(id, section.id, lookup, options);
    std::ranges::move(found, std::back_inserter(changes));
  }
  return changes;
}

// The instructions the flow of the script gets to from the given sections, whatever the tests give.
inline std::set<std::size_t> flowReached(const script::ScriptListing& listing,
                                         const std::vector<script::ListingSection>& sections) {
  std::set<std::size_t> seen;
  std::vector<std::size_t> pending;
  const auto push = [&](std::optional<std::size_t> index) {
    if (index && *index < listing.instructions.size() && seen.insert(*index).second) {
      pending.push_back(*index);
    }
  };
  for (const script::ListingSection& section : sections) {
    push(listing.indexAt(section.entry));
  }
  while (!pending.empty()) {
    const std::size_t index = pending.back();
    pending.pop_back();
    const script::ListingInstruction& instruction = listing.instructions[index];
    const std::optional<std::size_t> next = index + 1;
    switch (instruction.role) {
    case script::FlowRole::Jump:
    case script::FlowRole::Switch:
      for (const std::uint32_t target : instruction.targets) {
        push(listing.indexAt(target));
      }
      break;
    case script::FlowRole::Call:
    case script::FlowRole::Selection:
      for (const std::uint32_t target : instruction.targets) {
        push(listing.indexAt(target));
      }
      push(next);
      break;
    case script::FlowRole::If:
      for (const script::ConditionalJump& jump : instruction.conditionalJumps) {
        push(listing.indexAt(jump.target));
      }
      push(next);
      break;
    case script::FlowRole::Return:
    case script::FlowRole::FileJump:
    case script::FlowRole::MapChange:
    case script::FlowRole::EndSection:
    case script::FlowRole::EndScript:
    case script::FlowRole::Data:
      break;
    case script::FlowRole::Plain:
    case script::FlowRole::FileCall:
    case script::FlowRole::LoadScript:
      push(next);
      break;
    }
  }
  return seen;
}

// Hands every script of the disc to `add`: MAPHEAD.SCN as script 0 and DG.SCN's scripts from 1
// (its script 0 is a copy that the game never reads).
inline void
forEachDiscScript(const std::filesystem::path& discPath,
                  const std::function<void(std::uint16_t, std::span<const std::byte>)>& add) {
  auto image = disc::DiscImage::open(discPath);
  REQUIRE_MESSAGE(image.has_value(), (image ? std::string{} : image.error().message));
  auto volume = disc::readIsoVolume(*image);
  REQUIRE_MESSAGE(volume.has_value(), (volume ? std::string{} : volume.error().message));
  const auto read = [&](std::string_view path) {
    const auto found = std::ranges::find(volume->files, path, &disc::IsoFile::path);
    REQUIRE(found != volume->files.end());
    auto bytes = disc::readIsoFile(*image, *found);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? std::string{} : bytes.error().message));
    return std::move(*bytes);
  };
  add(script::MapHeadScript, read("SCN/MAPHEAD.SCN"));
  const auto pack = read("SCN/DG.SCN");
  const auto slots = script::readScriptTable(pack);
  REQUIRE_MESSAGE(slots.has_value(), (slots ? std::string{} : slots.error().message));
  for (std::size_t id = 1; id < slots->size(); ++id) {
    add(static_cast<std::uint16_t>(id),
        std::span{pack}.subspan((*slots)[id].offset, (*slots)[id].size));
  }
}

// Every script of the disc decoded, listed and structured. A REQUIRE stops the test case, so this
// fills `walked` instead of returning it.
inline void loadScripts(const std::filesystem::path& discPath,
                        std::map<std::uint16_t, Walked>& walked) {
  forEachDiscScript(discPath, [&walked](std::uint16_t id, std::span<const std::byte> bytes) {
    const auto disassembly = script::disassembleScript(bytes);
    REQUIRE(disassembly.has_value());
    auto listing = script::listingOf(*disassembly);
    auto structured = script::structureScript(listing);
    REQUIRE(structured.has_value());
    walked.emplace(id, Walked{.listing = std::move(listing), .structured = std::move(*structured)});
  });
}

inline script::ScriptLookup lookupOf(const std::map<std::uint16_t, Walked>& walked) {
  return [&walked](std::uint16_t id) -> std::optional<script::WalkableScript> {
    const auto found = walked.find(id);
    if (found == walked.end()) {
      return std::nullopt;
    }
    return script::WalkableScript{.listing = &found->second.listing,
                                  .structured = &found->second.structured};
  };
}

inline std::set<ChangeKey> keysOf(const std::vector<script::MapChange>& changes) {
  std::set<ChangeKey> keys;
  for (const script::MapChange& change : changes) {
    keys.insert(keyOf(change));
  }
  return keys;
}

inline script::WalkOptions walkOptions(std::size_t routineWalks, script::WalkMonitor& monitor) {
  return {.knownTriggers = {},
          .othersClear = false,
          .maximumPaths = script::DefaultMaximumPaths,
          .maximumRoutineWalks = routineWalks,
          .monitor = &monitor};
}

} // namespace disc_walk
