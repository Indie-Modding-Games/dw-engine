//! Statements: blocks, locals, functions, `if`, loops, `return`, assignments and calls.

use super::*;

impl Parser {
    /// The comments on lines of their own before the next token, as statements.
    fn own_line_comments(&mut self, block: &mut Block) {
        let line = self.peek().line;
        let ends = self.is_end();
        while let Some(comment) = self.comments.get(self.next_comment) {
            if comment.line >= line && !ends {
                break;
            }
            // A comment after code that no statement took (after `then`, say) lands here too, so
            // it is not lost.
            block.push(Stmt {
                line: comment.line,
                ..Stmt::new(StmtKind::Comment(comment.text.clone()))
            });
            self.next_comment += 1;
        }
    }

    /// The comment at the end of the line of the statement just read, when no code follows it on
    /// that line.
    fn trailing_comment(&mut self) -> Option<String> {
        let line = self.last_line;
        let comment = self.comments.get(self.next_comment)?;
        if comment.line != line || (self.peek().line == line && !self.is_end()) {
            return None;
        }
        self.next_comment += 1;
        Some(comment.text.clone())
    }

    fn block_ends(&self) -> bool {
        self.is_end() || self.is_name("end") || self.is_name("else") || self.is_name("elseif")
    }

    pub(super) fn block(&mut self) -> Result<Block> {
        let mut block = Block::new();
        loop {
            self.own_line_comments(&mut block);
            if self.block_ends() {
                // Comments before the closing keyword on their own lines belong here.
                break;
            }
            let line = self.peek().line;
            let kind = self.statement()?;
            let comment = self.trailing_comment();
            block.push(Stmt {
                kind,
                comment,
                line,
            });
            self.accept_symbol(";");
        }
        Ok(block)
    }

    pub(super) fn statement(&mut self) -> Result<StmtKind> {
        if self.accept_name("local") {
            return self.local();
        }
        if self.accept_name("function") {
            return self.function();
        }
        if self.accept_name("if") {
            return self.if_statement();
        }
        if self.accept_name("while") {
            let condition = self.expr()?;
            self.expect_name("do")?;
            let body = self.block()?;
            self.expect_name("end")?;
            return Ok(StmtKind::While { condition, body });
        }
        if self.accept_name("do") {
            let body = self.block()?;
            self.expect_name("end")?;
            return Ok(StmtKind::Do(body));
        }
        if self.accept_name("break") {
            return Ok(StmtKind::Break);
        }
        if self.accept_name("return") {
            return self.return_statement();
        }
        self.assign_or_call()
    }

    pub(super) fn local(&mut self) -> Result<StmtKind> {
        let name = self.identifier()?;
        let attrib = if self.accept_symbol("<") {
            let attrib = self.identifier()?;
            self.expect_symbol(">")?;
            Some(attrib)
        } else {
            None
        };
        self.expect_symbol("=")?;
        let value = self.expr()?;
        Ok(StmtKind::Local {
            name,
            attrib,
            value,
        })
    }

    pub(super) fn function(&mut self) -> Result<StmtKind> {
        let table = self.identifier()?;
        self.expect_symbol(".")?;
        let name = self.identifier()?;
        let params = self.params()?;
        let body = self.block()?;
        self.expect_name("end")?;
        Ok(StmtKind::Function {
            table,
            name,
            params,
            body,
        })
    }

    fn if_statement(&mut self) -> Result<StmtKind> {
        let mut arms = vec![self.arm()?];
        while self.accept_name("elseif") {
            arms.push(self.arm()?);
        }
        let otherwise = if self.accept_name("else") {
            Some(self.block()?)
        } else {
            None
        };
        self.expect_name("end")?;
        Ok(StmtKind::If { arms, otherwise })
    }

    /// An arm of an `if`: `<condition> then <block>`.
    fn arm(&mut self) -> Result<(Expr, Block)> {
        let condition = self.expr()?;
        self.expect_name("then")?;
        Ok((condition, self.block()?))
    }

    fn return_statement(&mut self) -> Result<StmtKind> {
        let mut values = Vec::new();
        if !self.block_ends() && !self.is_symbol(";") {
            values.push(self.expr()?);
            while self.accept_symbol(",") {
                values.push(self.expr()?);
            }
        }
        Ok(StmtKind::Return(values))
    }

    /// `name = value`, or a call.
    fn assign_or_call(&mut self) -> Result<StmtKind> {
        if matches!(&self.peek().kind, TokenKind::Name(name) if !is_keyword(name))
            && matches!(self.peek_at(1).kind, TokenKind::Symbol("="))
        {
            let name = self.identifier()?;
            self.next();
            let value = self.expr()?;
            return Ok(StmtKind::Assign { name, value });
        }
        let line = self.peek().line;
        let expr = self.suffixed()?;
        if !matches!(expr, Expr::Call(..)) {
            return Err(Error::at(line, "a statement that is not a call"));
        }
        Ok(StmtKind::Call(expr))
    }

    pub(super) fn params(&mut self) -> Result<Vec<String>> {
        self.expect_symbol("(")?;
        let mut params = Vec::new();
        if !self.is_symbol(")") {
            params.push(self.identifier()?);
            while self.accept_symbol(",") {
                params.push(self.identifier()?);
            }
        }
        self.expect_symbol(")")?;
        Ok(params)
    }
}
