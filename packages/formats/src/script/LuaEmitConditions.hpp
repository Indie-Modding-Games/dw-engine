#pragma once

#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "script/LuaEmitText.hpp"

// The Lua conditions of the emitter: an IF's entries as one boolean expression, each test in the
// domain script_value.c compares it in.
namespace dwe::formats::script::lua_emit {

// A boolean Lua expression, and whether it is a combination that needs parentheses inside another
// one.
struct Expression {
  std::string text;
  bool combined = false;
  bool alwaysFalse = false;
  // The results a later entry without AND or OR replaced: the original evaluates them and drops
  // them, so they are not in text.
  std::vector<std::string> replaced;
};

// The test of one IF entry, in the domain script_value.c compares it in; an item by its id when
// `items` (ids by number) names it.
std::string testText(const Condition& condition, std::span<const std::string> items,
                     std::uint32_t at, LuaEmitText& out);

// The result of an IF's entries before `entry`, folded left to right from false (script_interp.c:
// scriptIfInstruction): AND and OR combine with the result so far, any other test replaces it,
// and the jump entries leave it as it is. The reads are pure, so Lua's short circuit gives the
// same result.
Expression foldCondition(const ScriptListing& listing, const BranchCondition& condition,
                         std::span<const std::string> items, LuaEmitText& out);

// A note after an IF whose entries replaced a result: the listing shows the replaced entries, the
// condition does not (scriptIfInstruction keeps only the last result before an entry with no
// AND or OR).
std::string replacedNote(const Expression& condition);

} // namespace dwe::formats::script::lua_emit
