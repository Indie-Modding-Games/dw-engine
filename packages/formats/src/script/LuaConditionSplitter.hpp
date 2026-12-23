#pragma once

#include "LuaAst.hpp"
#include "LuaValues.hpp"

// An if whose condition the listing's IF cannot say, such as (a and b) or (c and d), as nested ifs
// that run the same branch: the listing's IF reads its tests from left to right, each joined to
// what the ones before it gave.
namespace dwe::formats::script::lua {

// The same if when every condition of it is one chain of tests.
LuaStatement withChainedConditions(LuaStatement statement, LiftErrors& errors);

} // namespace dwe::formats::script::lua
