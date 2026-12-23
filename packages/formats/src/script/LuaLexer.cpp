#include "LuaLexer.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <optional>
#include <utility>

namespace dwe::formats::script::lua {

namespace {

constexpr std::int64_t ByteLimit = 0x100;

bool isNameStart(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool isDigit(char c) {
  return c >= '0' && c <= '9';
}

bool isNameChar(char c) {
  return isNameStart(c) || isDigit(c);
}

bool isHexDigit(char c) {
  return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// Each step reads one token, a space or a comment, so a step starts where the last token ended.
class Lexer {
public:
  explicit Lexer(std::string_view code) : code_(code) {}

  core::Result<std::vector<Token>> run() {
    while (at_ < code_.size()) {
      place();
      tokenStart_ = at_;
      if (auto read = step(); !read) {
        return std::unexpected{read.error()};
      }
    }
    place();
    tokens_.push_back({.kind = TokenKind::End, .text = {}, .number = 0, .line = line_});
    tokens_.back().begin = tokens_.back().end = code_.size();
    return std::move(tokens_);
  }

private:
  [[nodiscard]] std::unexpected<core::Error> failHere(std::string_view what) const {
    return core::fail(std::format("line {}: {}", line_, what));
  }

  void place() {
    if (tokens_.size() > placed_) {
      tokens_.back().begin = tokenStart_;
      tokens_.back().end = at_;
      placed_ = tokens_.size();
    }
  }

  void push(TokenKind kind, std::string text, std::int64_t number = 0) {
    tokens_.push_back({.kind = kind, .text = std::move(text), .number = number, .line = line_});
  }

  core::Result<void> step() {
    const char c = code_[at_];
    if (c == '\n') {
      ++line_;
      ++at_;
      return {};
    }
    if (c == ' ' || c == '\t' || c == '\r') {
      ++at_;
      return {};
    }
    if (code_.substr(at_).starts_with("--")) {
      return skipComment();
    }
    if (isNameStart(c)) {
      readName();
      return {};
    }
    if (isDigit(c)) {
      return readNumber();
    }
    if (c == '"' || c == '\'') {
      return readString(c);
    }
    return readSymbol(c);
  }

  // The level of a long bracket ([[ or [=[) that starts at `from`, if one does.
  [[nodiscard]] std::optional<std::size_t> longBracket(std::size_t from) const {
    if (from >= code_.size() || code_[from] != '[') {
      return std::nullopt;
    }
    std::size_t level = 0;
    while (from + 1 + level < code_.size() && code_[from + 1 + level] == '=') {
      ++level;
    }
    if (from + 1 + level >= code_.size() || code_[from + 1 + level] != '[') {
      return std::nullopt;
    }
    return level;
  }

  core::Result<void> skipComment() {
    at_ += 2;
    const auto level = longBracket(at_);
    if (!level) {
      while (at_ < code_.size() && code_[at_] != '\n') {
        ++at_;
      }
      return {};
    }
    const std::string closing = "]" + std::string(*level, '=') + "]";
    const std::size_t end = code_.find(closing, at_);
    if (end == std::string_view::npos) {
      return failHere("a comment that does not end");
    }
    line_ += static_cast<std::size_t>(std::ranges::count(code_.substr(at_, end - at_), '\n'));
    at_ = end + closing.size();
    return {};
  }

  void readName() {
    const std::size_t start = at_;
    while (at_ < code_.size() && isNameChar(code_[at_])) {
      ++at_;
    }
    push(TokenKind::Name, std::string{code_.substr(start, at_ - start)});
  }

  core::Result<void> readNumber() {
    const bool hex = code_.substr(at_).starts_with("0x") || code_.substr(at_).starts_with("0X");
    const std::size_t start = hex ? at_ + 2 : at_;
    std::size_t end = start;
    while (end < code_.size() && (hex ? isHexDigit(code_[end]) : isDigit(code_[end]))) {
      ++end;
    }
    std::int64_t value = 0;
    const auto [last, error] = std::from_chars(code_.data() + start, code_.data() + end, value,
                                               hex ? HexBase : DecimalBase);
    if (error != std::errc{} || last != code_.data() + end || end == start ||
        (end < code_.size() && (isNameChar(code_[end]) || code_[end] == '.'))) {
      return failHere("a number the reader does not take (only whole numbers, decimal or 0x)");
    }
    push(TokenKind::Number, {}, value);
    at_ = end;
    return {};
  }

  core::Result<void> readString(char quote) {
    std::string value;
    ++at_;
    while (true) {
      if (at_ >= code_.size() || code_[at_] == '\n') {
        return failHere("a string that does not end on its line");
      }
      const char next = code_[at_++];
      if (next == quote) {
        break;
      }
      if (next != '\\') {
        value += next;
        continue;
      }
      if (auto escaped = readEscape(value); !escaped) {
        return escaped;
      }
    }
    push(TokenKind::String, std::move(value));
    return {};
  }

  // The character after a backslash, added to the string's value.
  core::Result<void> readEscape(std::string& value) {
    if (at_ >= code_.size()) {
      return failHere("a string that does not end on its line");
    }
    const char escaped = code_[at_++];
    if (escaped == 'n') {
      value += '\n';
    } else if (escaped == 't') {
      value += '\t';
    } else if (escaped == '\\' || escaped == '"' || escaped == '\'') {
      value += escaped;
    } else if (isDigit(escaped)) {
      int byte = escaped - '0';
      for (int digit = 1; digit < 3 && at_ < code_.size() && isDigit(code_[at_]); ++digit) {
        byte = (byte * DecimalBase) + (code_[at_++] - '0');
      }
      if (byte >= ByteLimit) {
        return failHere("a string escape past 255");
      }
      value += static_cast<char>(byte);
    } else {
      return failHere(std::format("a string escape \\{} the reader does not take", escaped));
    }
    return {};
  }

  core::Result<void> readSymbol(char c) {
    const std::string_view two = code_.substr(at_, 2);
    if (two == "==" || two == "~=" || two == ">=" || two == "<=") {
      push(TokenKind::Symbol, std::string{two});
      at_ += 2;
      return {};
    }
    if (std::string_view{"(){}[]=<>,.;-+"}.contains(c)) {
      push(TokenKind::Symbol, std::string(1, c));
      ++at_;
      return {};
    }
    return failHere(std::format("the character {:#04x} is not Lua the reader takes",
                                static_cast<unsigned char>(c)));
  }

  std::string_view code_;
  std::vector<Token> tokens_;
  std::size_t line_ = 1;
  std::size_t at_ = 0;
  std::size_t tokenStart_ = 0;
  std::size_t placed_ = 0;
};

} // namespace

core::Result<std::vector<Token>> tokenize(std::string_view code) {
  return Lexer{code}.run();
}

} // namespace dwe::formats::script::lua
