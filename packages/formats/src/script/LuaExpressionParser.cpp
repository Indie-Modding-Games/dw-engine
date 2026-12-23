#include <format>
#include <utility>

#include "LuaParser.hpp"

namespace dwe::formats::script::lua {

LuaExpression ExpressionParser::binary(LuaExpression::Kind kind, LuaExpression lhs,
                                       LuaExpression rhs) {
  LuaExpression result = expressionOf(kind, lhs.line);
  result.operands.push_back(std::move(lhs));
  result.operands.push_back(std::move(rhs));
  return result;
}

LuaExpression ExpressionParser::orExpression() {
  LuaExpression result = andExpression();
  while (!cursor_->failed() && cursor_->accept("or")) {
    result = binary(LuaExpression::Kind::Or, std::move(result), andExpression());
  }
  return result;
}

LuaExpression ExpressionParser::andExpression() {
  LuaExpression result = comparison();
  while (!cursor_->failed() && cursor_->accept("and")) {
    result = binary(LuaExpression::Kind::And, std::move(result), comparison());
  }
  return result;
}

LuaExpression ExpressionParser::comparison() {
  LuaExpression lhs = sum();
  for (const std::string_view op : {"==", "~=", ">=", "<=", ">", "<"}) {
    if (!cursor_->failed() && cursor_->accept(op)) {
      LuaExpression result = binary(LuaExpression::Kind::Compare, std::move(lhs), sum());
      result.text = std::string{op};
      return result;
    }
  }
  return lhs;
}

LuaExpression ExpressionParser::sum() {
  LuaExpression result = unary();
  while (!cursor_->failed() && cursor_->accept("+")) {
    result = binary(LuaExpression::Kind::Add, std::move(result), unary());
  }
  return result;
}

LuaExpression ExpressionParser::unary() {
  const std::size_t line = cursor_->peek().line;
  if (cursor_->accept("not")) {
    LuaExpression result = expressionOf(LuaExpression::Kind::Not, line);
    result.operands.push_back(unary());
    return result;
  }
  if (cursor_->accept("-")) {
    LuaExpression operand = unary();
    if (operand.kind == LuaExpression::Kind::Number) {
      operand.number = -operand.number;
      return operand;
    }
    LuaExpression result = expressionOf(LuaExpression::Kind::Negate, line);
    result.operands.push_back(std::move(operand));
    return result;
  }
  return primary();
}

LuaExpression ExpressionParser::primary() {
  LuaExpression result = expressionOf(LuaExpression::Kind::Nil, cursor_->peek().line);
  if (auto read = literal(result)) {
    return std::move(*read);
  }
  if (cursor_->accept("{")) {
    return table(std::move(result));
  }
  return reference(std::move(result));
}

// A number, a string, nil, true, false or an expression in parentheses.
std::optional<LuaExpression> ExpressionParser::literal(LuaExpression& result) {
  const Token& token = cursor_->peek();
  if (token.kind == TokenKind::Number) {
    result.kind = LuaExpression::Kind::Number;
    result.number = cursor_->next().number;
  } else if (token.kind == TokenKind::String) {
    result.kind = LuaExpression::Kind::String;
    result.text = cursor_->next().text;
  } else if (cursor_->accept("nil")) {
    result.kind = LuaExpression::Kind::Nil;
  } else if (cursor_->accept("true")) {
    result.kind = LuaExpression::Kind::True;
  } else if (cursor_->accept("false")) {
    result.kind = LuaExpression::Kind::False;
  } else if (cursor_->accept("(")) {
    result.kind = LuaExpression::Kind::Parenthesized;
    result.operands.push_back(expression());
    cursor_->expect(")");
  } else {
    return std::nullopt;
  }
  return std::move(result);
}

// A name, a field (object.name) or a call of either.
LuaExpression ExpressionParser::reference(LuaExpression result) {
  result.kind = LuaExpression::Kind::Name;
  result.text = cursor_->name();
  if (cursor_->accept(".")) {
    result.kind = LuaExpression::Kind::Field;
    result.object = std::move(result.text);
    result.text = cursor_->name();
  }
  if (cursor_->accept("(")) {
    result.kind = LuaExpression::Kind::Call;
    while (!cursor_->failed() && !cursor_->is(")")) {
      result.operands.push_back(expression());
      if (!cursor_->accept(",")) {
        break;
      }
    }
    cursor_->expect(")");
  }
  return result;
}

LuaExpression ExpressionParser::table(LuaExpression result) {
  result.kind = LuaExpression::Kind::Table;
  while (!cursor_->failed() && !cursor_->is("}")) {
    TableKey key;
    if (cursor_->accept("[")) {
      const LuaExpression index = expression();
      if (index.kind != LuaExpression::Kind::Number) {
        cursor_->failAt(cursor_->peek(), "a table key that is not a number");
      }
      key.index = index.number;
      cursor_->expect("]");
    } else {
      key.name = cursor_->name();
    }
    cursor_->expect("=");
    result.keys.push_back(std::move(key));
    result.operands.push_back(expression());
    if (!cursor_->accept(",") && !cursor_->accept(";")) {
      break;
    }
  }
  cursor_->expect("}");
  return result;
}

} // namespace dwe::formats::script::lua
