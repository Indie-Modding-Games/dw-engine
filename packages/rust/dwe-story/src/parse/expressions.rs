//! Expressions: operators by precedence, suffixes (fields, indexes, calls), literals and tables.

use super::*;

impl Parser {
    pub(super) fn expr(&mut self) -> Result<Expr> {
        self.binary(1)
    }

    fn binary(&mut self, lowest: u8) -> Result<Expr> {
        let mut left = self.unary()?;
        while let Some(op) = self.binop() {
            if op.precedence() < lowest {
                break;
            }
            self.next();
            let right = self.binary(op.precedence() + 1)?;
            left = Expr::Binary(op, Box::new(left), Box::new(right));
        }
        Ok(left)
    }

    fn binop(&self) -> Option<BinOp> {
        Some(match &self.peek().kind {
            TokenKind::Symbol("==") => BinOp::Eq,
            TokenKind::Symbol("~=") => BinOp::Ne,
            TokenKind::Symbol("<") => BinOp::Lt,
            TokenKind::Symbol("<=") => BinOp::Le,
            TokenKind::Symbol(">") => BinOp::Gt,
            TokenKind::Symbol(">=") => BinOp::Ge,
            TokenKind::Symbol("+") => BinOp::Add,
            TokenKind::Symbol("-") => BinOp::Sub,
            TokenKind::Name(name) if name == "and" => BinOp::And,
            TokenKind::Name(name) if name == "or" => BinOp::Or,
            _ => return None,
        })
    }

    fn unary(&mut self) -> Result<Expr> {
        if self.accept_name("not") {
            return Ok(Expr::Not(Box::new(self.unary()?)));
        }
        if self.is_symbol("-") {
            if let TokenKind::Number(number) = self.peek_at(1).kind {
                self.next();
                self.next();
                return Ok(Expr::Number(-number));
            }
            return Err(Error::at(
                self.peek().line,
                "a minus that is not before a number",
            ));
        }
        self.suffixed()
    }

    pub(super) fn suffixed(&mut self) -> Result<Expr> {
        let mut expr = self.primary()?;
        loop {
            if self.accept_symbol(".") {
                let name = self.identifier()?;
                expr = Expr::Field(Box::new(expr), name);
            } else if self.is_symbol("(") {
                self.next();
                let mut arguments = Vec::new();
                if !self.is_symbol(")") {
                    arguments.push(self.expr()?);
                    while self.accept_symbol(",") {
                        arguments.push(self.expr()?);
                    }
                }
                self.expect_symbol(")")?;
                expr = Expr::Call(Box::new(expr), arguments);
            } else {
                return Ok(expr);
            }
        }
    }

    fn primary(&mut self) -> Result<Expr> {
        let token = self.peek().clone();
        match token.kind {
            TokenKind::Number(number) => {
                self.next();
                Ok(Expr::Number(number))
            }
            TokenKind::Str(text) => {
                self.next();
                Ok(Expr::Str(text))
            }
            TokenKind::Name(name) => match name.as_str() {
                "nil" => {
                    self.next();
                    Ok(Expr::Nil)
                }
                "true" | "false" => {
                    self.next();
                    Ok(Expr::Bool(name == "true"))
                }
                "function" => {
                    self.next();
                    let params = self.params()?;
                    let body = self.block()?;
                    self.expect_name("end")?;
                    Ok(Expr::Function { params, body })
                }
                _ if is_keyword(&name) => Err(self.unexpected("a value")),
                _ => {
                    self.next();
                    Ok(Expr::Name(name))
                }
            },
            TokenKind::Symbol("(") => {
                self.next();
                let inner = self.expr()?;
                self.expect_symbol(")")?;
                Ok(Expr::Paren(Box::new(inner)))
            }
            TokenKind::Symbol("{") => {
                self.next();
                self.table()
            }
            _ => Err(self.unexpected("a value")),
        }
    }

    pub(super) fn table(&mut self) -> Result<Expr> {
        let mut fields = Vec::new();
        while !self.is_symbol("}") {
            if self.accept_symbol("[") {
                let key = self.expr()?;
                self.expect_symbol("]")?;
                self.expect_symbol("=")?;
                fields.push(TableField::Keyed(key, self.expr()?));
            } else if matches!(&self.peek().kind, TokenKind::Name(name) if !is_keyword(name))
                && matches!(self.peek_at(1).kind, TokenKind::Symbol("="))
            {
                let name = self.identifier()?;
                self.next();
                fields.push(TableField::Named(name, self.expr()?));
            } else {
                fields.push(TableField::Positional(self.expr()?));
            }
            // Comments inside a table constructor (the generated sections table has none) are
            // skipped.
            if !self.accept_symbol(",") && !self.accept_symbol(";") {
                break;
            }
            self.skip_comments_before_next();
        }
        self.expect_symbol("}")?;
        Ok(Expr::Table(fields))
    }

    fn skip_comments_before_next(&mut self) {
        let line = self.peek().line;
        while self
            .comments
            .get(self.next_comment)
            .is_some_and(|comment| comment.line < line)
        {
            self.next_comment += 1;
        }
    }
}
