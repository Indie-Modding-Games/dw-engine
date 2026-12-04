#pragma once

#include <dwe/formats/script/lua_reader.hpp>
#include <dwe/formats/script/script_listing.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// The instructions of a listing being read back, each at the offset of the line that runs it: the
// line map's, or the next number without one.
namespace dwe::formats::script::lua {

class ListingBuilder {
public:
  explicit ListingBuilder(const LuaLineMap* lines) : lines_(lines) {}

  // Adds an instruction run at a line, or finds the one the line map already put at its offset;
  // returns its id. A placeholder is the entry of a function, which no statement ran.
  std::size_t place(std::size_t line, ListingInstruction instruction, bool placeholder = false);
  // The placeholder a function starts at; the emitter names a function by that offset.
  std::size_t placeEntry(std::string_view function, std::size_t line);
  [[nodiscard]] std::uint32_t offsetAt(std::size_t id) const;
  // A line that jumps to the instruction `id` (of routines.<routine>) by the line map.
  void checkJump(std::size_t line, std::size_t id, std::string_view routine);
  // Every line of the line map runs an instruction.
  void checkAllLinesUsed();
  // Why the line map does not match the module, if it does not.
  [[nodiscard]] const std::optional<std::string>& inconsistency() const { return inconsistency_; }
  // Puts the instructions in offset order and the statements on their indices.
  void finish(LuaListing& result);

private:
  struct Pending {
    ListingInstruction instruction;
    bool placeholder = true;
  };

  std::uint32_t offsetOf(std::size_t line);
  void inconsistent(std::string message);
  void merge(Pending& existing, std::size_t line, ListingInstruction instruction);

  const LuaLineMap* lines_;
  std::vector<Pending> pending_;
  std::map<std::uint32_t, std::size_t> byOffset_;
  std::set<std::size_t> usedLines_;
  std::uint32_t nextOffset_ = 0;
  std::optional<std::string> inconsistency_;
};

} // namespace dwe::formats::script::lua
