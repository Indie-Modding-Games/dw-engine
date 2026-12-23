#pragma once

#include <VirtualFileSystem.hpp>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// Each ruleset of the stack with its sections and the tables it patches, read as the game reads
// them: a patch of an entry or a section that is not there turns the whole pack off. Only on a
// stack where the game's own ruleset loads; without the base's tables none does.
void checkRulesets(const assets::VirtualFileSystem& stack, ValidationLog& log);

} // namespace dwe::dwx::validation
