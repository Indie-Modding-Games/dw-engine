#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "script/LuaLexer.hpp"

using dwe::formats::script::lua::Token;
using dwe::formats::script::lua::tokenize;
using dwe::formats::script::lua::TokenKind;

TEST_CASE("the lua lexer reads names, numbers, strings and symbols with their places") {
  const auto tokens = tokenize("local x = 0x1F -- note\nif x ~= 'a\\tb' then");
  REQUIRE(tokens);
  const std::vector<Token>& list = *tokens;
  REQUIRE(list.size() == 10);
  CHECK(list[0].kind == TokenKind::Name);
  CHECK(list[0].text == "local");
  CHECK(list[0].begin == 0);
  CHECK(list[0].end == 5);
  CHECK(list[3].kind == TokenKind::Number);
  CHECK(list[3].number == 31);
  CHECK(list[3].line == 1);
  CHECK(list[4].text == "if");
  CHECK(list[4].line == 2);
  CHECK(list[6].kind == TokenKind::Symbol);
  CHECK(list[6].text == "~=");
  CHECK(list[7].kind == TokenKind::String);
  CHECK(list[7].text == "a\tb");
  CHECK(list[9].kind == TokenKind::End);
}

TEST_CASE("the lua lexer skips long comments and counts their lines") {
  const auto tokens = tokenize("--[==[ one\ntwo ]] three\n]==] done");
  REQUIRE(tokens);
  REQUIRE(tokens->size() == 2);
  CHECK(tokens->front().text == "done");
  CHECK(tokens->front().line == 3);
}

TEST_CASE("the lua lexer fails on the line of what it does not take") {
  const auto failure = [](const std::string& code) {
    const auto tokens = tokenize(code);
    REQUIRE_FALSE(tokens);
    return tokens.error().message;
  };
  CHECK(failure("x = 1.5") ==
        "line 1: a number the reader does not take (only whole numbers, decimal or 0x)");
  CHECK(failure("\nx = 'open") == "line 2: a string that does not end on its line");
  CHECK(failure("x = '\\300'") == "line 1: a string escape past 255");
  CHECK(failure("--[[ never closed") == "line 1: a comment that does not end");
  CHECK(failure("x = #y").starts_with("line 1: the character 0x23"));
}
