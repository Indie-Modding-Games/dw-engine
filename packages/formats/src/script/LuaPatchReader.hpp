#pragma once

#include <CoreError.hpp>
#include <ScriptLuaReader.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LuaLexer.hpp"
#include "LuaParser.hpp"

// A patch of a module (readLuaPatch): its named numbers, private routines and section functions,
// each body cut out of the code.
namespace dwe::formats::script::lua {

using NamedNumbers = std::map<std::string, std::int64_t, std::less<>>;

// The line of an error of the reader ("line N: ..."), and the rest.
std::optional<std::pair<std::size_t, std::string_view>> errorLine(std::string_view message);

// A patch's code with each of its named numbers (a name read on its own, not a field) written as
// the number.
std::string withConstants(std::string_view code, const NamedNumbers& constants);

// A function's body being cut: the pieces between its calls of `original`.
struct PatchBodyCut {
  std::vector<std::string> pieces;
  std::string piece;
  std::size_t copied = 0;
  // The blocks open in the body: the function's own `end` closes the last.
  std::size_t depth = 1;
};

enum class PatchBodyStep : std::uint8_t { Next, Skipped, Done, Failed };

// Reads a patch's tokens: the shape readLuaPatch describes.
class PatchReader {
public:
  PatchReader(std::string_view code, std::vector<Token> tokens, LuaPatch& patch);

  // The named numbers at the top of the patch (local Name <const> = 5).
  [[nodiscard]] const NamedNumbers& constants() const { return constants_; }
  core::Result<void> read();

private:
  void readTop();
  void readTable();
  void checkReferences();
  void topLocal();
  void routinesLocal();
  void privateRoutine();
  void readSections(std::vector<LuaPatchSection>& into, bool rewrites);
  void readSection(std::vector<LuaPatchSection>& into, bool rewrites);
  std::optional<std::vector<std::string>> body(const Token& open, std::string_view original,
                                               std::size_t copied, std::string_view unended);
  PatchBodyStep bodyName(const Token& token, std::string_view original, PatchBodyCut& cut);

  std::string_view code_;
  ParseCursor cursor_;
  LuaPatch* patch_;
  bool routinesTable_ = false;
  NamedNumbers constants_;
  // The names of the patch's local functions, from where each starts.
  std::set<std::string, std::less<>> helpers_;
  // Each routines.<name> the bodies use, and its line.
  std::vector<std::pair<std::string, std::size_t>> references_;
};

} // namespace dwe::formats::script::lua
