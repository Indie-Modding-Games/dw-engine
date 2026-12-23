#include <algorithm>
#include <format>
#include <utility>

#include "LuaPatchReader.hpp"
#include "LuaValues.hpp"

// The sections of a patch and the bodies of its functions.
namespace dwe::formats::script::lua {

namespace {

bool opensBlock(std::string_view word) {
  return word == "function" || word == "do" || word == "if" || word == "repeat";
}

} // namespace

// [<id>] = function(original) ... end
void PatchReader::readSection(std::vector<LuaPatchSection>& into, bool rewrites) {
  const Token& open = cursor_.peek();
  cursor_.expect("[");
  const Token& id = cursor_.next();
  if (id.kind != TokenKind::Number || !std::in_range<std::uint16_t>(id.number)) {
    cursor_.failAt(id, "a section that is not a number from 0 to 65535");
  }
  cursor_.expect("]");
  cursor_.expect("=");
  if (!cursor_.accept("function")) {
    cursor_.failAt(cursor_.peek(), "a section that is not [<id>] = function(original) ... end");
    return;
  }
  cursor_.expect("(");
  std::string original;
  if (cursor_.peek().kind == TokenKind::Name && !cursor_.is(")")) {
    if (rewrites) {
      cursor_.failAt(cursor_.peek(), "a rewrite with a parameter: a rewrite has no original");
      return;
    }
    original = cursor_.next().text;
  }
  const Token& close = cursor_.peek();
  cursor_.expect(")");
  if (cursor_.failed()) {
    return;
  }
  LuaPatchSection section{
      .id = static_cast<std::uint16_t>(id.number), .pieces = {}, .line = close.line};
  if (std::ranges::contains(into, section.id, &LuaPatchSection::id)) {
    cursor_.failAt(open, std::format("section {:#06x} is in the patch twice", section.id));
    return;
  }
  auto pieces = body(open, original, close.end, "a section's function that does not end");
  if (!pieces) {
    return;
  }
  section.pieces = std::move(*pieces);
  into.push_back(std::move(section));
}

// A function's body, from `copied` to its own `end` (consumed): cut where it calls `original`
// (none: a name it does not have), with story's constants as the module's locals, the patch's
// local functions as private routines, and its routines.<name> noted for read() to check.
std::optional<std::vector<std::string>> PatchReader::body(const Token& open,
                                                          std::string_view original,
                                                          std::size_t copied,
                                                          std::string_view unended) {
  PatchBodyCut cut{.pieces = {}, .piece = {}, .copied = copied, .depth = 1};
  while (!cursor_.failed()) {
    const Token& token = cursor_.peek();
    if (token.kind == TokenKind::End) {
      cursor_.failAt(open, unended);
      return std::nullopt;
    }
    const PatchBodyStep step =
        token.kind == TokenKind::Name ? bodyName(token, original, cut) : PatchBodyStep::Next;
    if (step == PatchBodyStep::Done) {
      return std::move(cut.pieces);
    }
    if (step == PatchBodyStep::Failed) {
      return std::nullopt;
    }
    if (step == PatchBodyStep::Next) {
      cursor_.next();
    }
  }
  return std::nullopt;
}

// A name in a body: a block that opens or ends, a call of the original, one of story's constants
// or a routine the body uses.
PatchBodyStep PatchReader::bodyName(const Token& token, std::string_view original,
                                    PatchBodyCut& cut) {
  if (opensBlock(token.text)) {
    ++cut.depth;
    return PatchBodyStep::Next;
  }
  if ((token.text == "end" || token.text == "until") && --cut.depth == 0) {
    cut.piece += code_.substr(cut.copied, token.begin - cut.copied);
    cut.pieces.push_back(std::move(cut.piece));
    cursor_.next();
    return PatchBodyStep::Done;
  }
  if (!original.empty() && token.text == original) {
    if (!cursor_.is("(", 1) || !cursor_.is(")", 2)) {
      cursor_.failAt(token, std::format("{} used other than as {}(): the walk cannot follow it",
                                        original, original));
      return PatchBodyStep::Failed;
    }
    cut.piece += code_.substr(cut.copied, token.begin - cut.copied);
    cut.pieces.push_back(std::exchange(cut.piece, {}));
    cut.copied = cursor_.peek(2).end;
    cursor_.skip(3);
    return PatchBodyStep::Skipped;
  }
  if (token.text == StoryTable && cursor_.is(".", 1) &&
      std::ranges::contains(StoryConstants, cursor_.peek(2).text)) {
    cut.piece += code_.substr(cut.copied, token.begin - cut.copied);
    cut.piece += cursor_.peek(2).text;
    cut.copied = cursor_.peek(2).end;
    cursor_.skip(3);
    return PatchBodyStep::Skipped;
  }
  if (cursor_.is("(", 1) && cursor_.previous().text != "." && helpers_.contains(token.text)) {
    cut.piece += code_.substr(cut.copied, token.begin - cut.copied);
    cut.piece += std::format("{}.", RoutinesTable);
    cut.copied = token.begin;
    return PatchBodyStep::Next;
  }
  if (token.text == RoutinesTable && cursor_.is(".", 1) &&
      cursor_.peek(2).kind == TokenKind::Name) {
    references_.emplace_back(cursor_.peek(2).text, token.line);
  }
  return PatchBodyStep::Next;
}

} // namespace dwe::formats::script::lua
