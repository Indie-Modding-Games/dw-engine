#pragma once

#include <CoreError.hpp>
#include <SpeciesFolder.hpp>

#include <map>
#include <span>
#include <string>
#include <string_view>

namespace dwe::species {

// The species of one author shown as a mods pack while the central tables last (A4): its
// pack.yaml and its rows of data/digimon, data/raise and the species names, generated from the
// folders. Keyed by the file's path in the pack.
using PackTexts = std::map<std::string, std::string, std::less<>>;
// The mods packs some of a pack's species come in, which the pack needs mounted.
using PackCarriers = std::span<const std::string>;

// `priority` is the pack's place in the load order, so a later pack stacks higher; `boneCounts` is
// each species' joint count, from its contract, in the order of `species`.
core::Result<PackTexts> packTables(std::string_view author, std::int32_t priority,
                                   std::span<const SpeciesFolder* const> species,
                                   std::span<const std::int32_t> boneCounts,
                                   PackCarriers carriers = {});

// The joint count a model contract promises (its joint_parents).
core::Result<std::int32_t> contractBoneCount(std::string_view contract);

} // namespace dwe::species
