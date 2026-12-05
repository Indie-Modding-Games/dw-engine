#pragma once

#include <TextTable.hpp>

#include <string>
#include <string_view>

// The keys and names of text tables, shared by their reader and their checks.
namespace dwe::assets::text {

// A segment of a key: a-z, 0-9 and _.
bool isKeySegment(std::string_view segment);

// A key of a table file: segments joined by dots.
bool isEntryKey(std::string_view key);

// The asset id of a table, as its messages name it.
std::string tableIdText(const TextTableName& name);

} // namespace dwe::assets::text
