#include "LuaPatchReader.hpp"

#include <algorithm>
#include <charconv>
#include <format>

#include "LuaValues.hpp"

namespace dwe::formats::script::lua {

std::optional<std::pair<std::size_t, std::string_view>> errorLine(std::string_view message) {
  constexpr std::string_view Prefix = "line ";
  if (!message.starts_with(Prefix)) {
    return std::nullopt;
  }
  const std::string_view rest = message.substr(Prefix.size());
  std::size_t line = 0;
  const auto [end, error] = std::from_chars(rest.data(), rest.data() + rest.size(), line);
  const std::string_view after = rest.substr(static_cast<std::size_t>(end - rest.data()));
  if (error != std::errc{} || !after.starts_with(": ")) {
    return std::nullopt;
  }
  return std::pair{line, after.substr(2)};
}

std::string withConstants(std::string_view code, const NamedNumbers& constants) {
  const auto tokens = tokenize(code);
  if (!tokens || constants.empty()) {
    return std::string{code};
  }
  std::string result;
  std::size_t copied = 0;
  for (std::size_t index = 0; index < tokens->size(); ++index) {
    const Token& name = (*tokens)[index];
    const bool field =
        index > 0 && ((*tokens)[index - 1].text == "." || (*tokens)[index - 1].text == ":");
    if (name.kind != TokenKind::Name || field) {
      continue;
    }
    if (const auto found = constants.find(name.text); found != constants.end()) {
      result += code.substr(copied, name.begin - copied);
      result += std::to_string(found->second);
      copied = name.end;
    }
  }
  result += code.substr(copied);
  return result;
}

PatchReader::PatchReader(std::string_view code, std::vector<Token> tokens, LuaPatch& patch)
    : code_(code), cursor_(std::move(tokens), patch.name + ":"), patch_(&patch) {}

core::Result<void> PatchReader::read() {
  readTop();
  readTable();
  checkReferences();
  if (cursor_.failed()) {
    return core::fail(*cursor_.error());
  }
  return {};
}

void PatchReader::readTop() {
  while (!cursor_.failed()) {
    if (cursor_.is("local") && cursor_.is(RoutinesTable, 1)) {
      routinesLocal();
    } else if (cursor_.is("function") || (cursor_.is("local") && cursor_.is("function", 1))) {
      privateRoutine();
    } else if (cursor_.accept("local")) {
      topLocal();
    } else {
      break;
    }
  }
}

// return { script = <id>, sections = { ... }, rewrites = { ... } }, the end of the patch.
void PatchReader::readTable() {
  const Token& returned = cursor_.peek();
  cursor_.expect("return");
  cursor_.expect("{");
  bool script = false;
  bool sections = false;
  while (!cursor_.failed() && !cursor_.is("}")) {
    const Token& key = cursor_.peek();
    if (cursor_.accept("script")) {
      cursor_.expect("=");
      script = true;
      const Token& value = cursor_.next();
      if (value.kind != TokenKind::Number || !std::in_range<std::uint16_t>(value.number)) {
        cursor_.failAt(value, "a script that is not a number from 0 to 65535");
      }
      patch_->script = static_cast<std::uint16_t>(value.number);
    } else if (cursor_.accept("sections")) {
      cursor_.expect("=");
      sections = true;
      readSections(patch_->sections, false);
    } else if (cursor_.accept("rewrites")) {
      cursor_.expect("=");
      sections = true;
      readSections(patch_->rewrites, true);
    } else {
      cursor_.failAt(key, std::format("'{}' in the patch's table, which has only script, "
                                      "sections and rewrites",
                                      key.text));
    }
    if (!cursor_.accept(",") && !cursor_.accept(";")) {
      break;
    }
  }
  cursor_.expect("}");
  cursor_.accept(";");
  if (!cursor_.failed() && cursor_.peek().kind != TokenKind::End) {
    cursor_.failAt(cursor_.peek(), "code after the patch's table");
  }
  if (!cursor_.failed() && (!script || !sections)) {
    cursor_.failAt(returned, "the patch does not return { script = <id>, sections = { ... } }");
  }
}

void PatchReader::checkReferences() {
  for (const auto& [name, line] : references_) {
    if (!cursor_.failed() &&
        !std::ranges::contains(patch_->routines, name, &LuaPatchRoutine::name)) {
      cursor_.failAtLine(line, std::format("{}.{} is not defined in the patch (a patch reaches no "
                                           "routine of the module's but through original())",
                                           RoutinesTable, name));
    }
  }
}

// local story <const> = story, local ENDED <const> = story.ENDED: the module has the same. Or a
// named number, local Name <const> = 5, which the patch's code then reads as that number.
void PatchReader::topLocal() {
  const Token& local = cursor_.next();
  bool constant = false;
  if (cursor_.accept("<")) {
    constant = cursor_.is("const");
    cursor_.next();
    cursor_.expect(">");
  }
  cursor_.expect("=");
  const bool negative = cursor_.is("-") && cursor_.peek(1).kind == TokenKind::Number;
  if (constant && local.kind == TokenKind::Name && local.text != StoryTable &&
      (cursor_.peek().kind == TokenKind::Number || negative)) {
    if (negative) {
      cursor_.next();
    }
    const std::int64_t value = cursor_.next().number;
    constants_[local.text] = negative ? -value : value;
    return;
  }
  const bool story = cursor_.accept(StoryTable);
  std::string field;
  if (story && cursor_.accept(".")) {
    field = cursor_.next().text;
  }
  const bool same = field.empty() ? local.text == StoryTable : field == local.text;
  if (!cursor_.failed() && (!story || !same)) {
    cursor_.failAt(local, "a local at the top of a patch that is not one of story's own names "
                          "(local story <const> = story, local ENDED <const> = story.ENDED) or a "
                          "named number (local Name <const> = 5)");
  }
}

// local routines = {}: the table of the patch's private routines.
void PatchReader::routinesLocal() {
  const Token& local = cursor_.next();
  cursor_.next();
  if (routinesTable_) {
    cursor_.failAt(local, std::format("local {} twice at the top of the patch", RoutinesTable));
  }
  cursor_.expect("=");
  cursor_.expect("{");
  cursor_.expect("}");
  routinesTable_ = true;
}

// function routines.<name>() ... end: a routine of the patch's own. Or local function
// <name>(<parameters>) ... end, one that the patch's code calls by its name alone.
void PatchReader::privateRoutine() {
  const bool local = cursor_.accept("local");
  const Token& open = cursor_.next();
  if (!local && !routinesTable_) {
    cursor_.failAt(open, std::format("a function at the top of a patch before local {} = {{}}",
                                     RoutinesTable));
    return;
  }
  if (!local) {
    cursor_.expect(RoutinesTable);
    cursor_.expect(".");
  }
  const Token& name = cursor_.peek();
  cursor_.name();
  if (local) {
    helpers_.insert(name.text);
  }
  cursor_.expect("(");
  std::vector<std::string> parameters = local ? cursor_.parameters() : std::vector<std::string>{};
  const Token& close = cursor_.peek();
  if (!local && !cursor_.is(")")) {
    cursor_.failAt(close, "a routine of the patch with parameters: write it as a local function");
  }
  cursor_.expect(")");
  if (cursor_.failed()) {
    return;
  }
  if (std::ranges::contains(patch_->routines, name.text, &LuaPatchRoutine::name)) {
    cursor_.failAt(name,
                   std::format("{}.{} is defined twice in the patch", RoutinesTable, name.text));
    return;
  }
  auto pieces = body(open, {}, close.end, "a routine's function that does not end");
  if (!pieces) {
    return;
  }
  patch_->routines.push_back({.name = name.text,
                              .parameters = std::move(parameters),
                              .body = std::move(pieces->front()),
                              .line = close.line});
}

void PatchReader::readSections(std::vector<LuaPatchSection>& into, bool rewrites) {
  cursor_.expect("{");
  while (!cursor_.failed() && !cursor_.is("}")) {
    readSection(into, rewrites);
    if (!cursor_.accept(",") && !cursor_.accept(";")) {
      break;
    }
  }
  cursor_.expect("}");
}

} // namespace dwe::formats::script::lua
