//! Reads story Lua into the tree of [`crate::ast`]. It reads the forms the extractor's emitter
//! writes and story patches use (locals, `function routines.<name>()`, `if`/`elseif`/`else`,
//! `while`, `do`, `break`, `return`, assignments, calls, tables and anonymous functions) and fails on
//! anything else with the line, like the engine's reader.

use crate::ast::{BinOp, Block, Expr, Stmt, StmtKind, TableField};
use crate::lex::{Comment, Token, TokenKind, tokenize};
use crate::{Error, Result};

mod expressions;
mod statements;

/// Parses a whole chunk.
pub fn parse_chunk(code: &str) -> Result<Block> {
    let (tokens, comments) = tokenize(code)?;
    let mut parser = Parser {
        tokens,
        comments,
        at: 0,
        next_comment: 0,
        last_line: 0,
    };
    let block = parser.block()?;
    if !parser.is_end() {
        return Err(parser.unexpected("the end of the code"));
    }
    Ok(block)
}

/// Parses the statements of a block on their own (a section's body in the raw editor).
pub fn parse_block(code: &str) -> Result<Block> {
    parse_chunk(code)
}

/// Parses one expression on its own (a condition or an operand typed in the editor).
pub fn parse_expr(code: &str) -> Result<Expr> {
    let block = parse_chunk(&format!("return {code}"))?;
    match block.as_slice() {
        [
            Stmt {
                kind: StmtKind::Return(values),
                ..
            },
        ] if values.len() == 1 => Ok(values[0].clone()),
        _ => Err(Error::Invalid("not one expression".to_owned())),
    }
}

struct Parser {
    tokens: Vec<Token>,
    comments: Vec<Comment>,
    at: usize,
    next_comment: usize,
    /// The line of the last token taken.
    last_line: usize,
}

impl Parser {
    fn peek(&self) -> &Token {
        &self.tokens[self.at.min(self.tokens.len() - 1)]
    }

    fn peek_at(&self, ahead: usize) -> &Token {
        &self.tokens[(self.at + ahead).min(self.tokens.len() - 1)]
    }

    fn next(&mut self) -> Token {
        let token = self.peek().clone();
        if self.at < self.tokens.len() - 1 {
            self.at += 1;
        }
        self.last_line = token.line;
        token
    }

    fn is_end(&self) -> bool {
        self.peek().kind == TokenKind::End
    }

    fn is_name(&self, name: &str) -> bool {
        matches!(&self.peek().kind, TokenKind::Name(n) if n == name)
    }

    fn is_symbol(&self, symbol: &str) -> bool {
        matches!(&self.peek().kind, TokenKind::Symbol(s) if *s == symbol)
    }

    /// `name =` ahead: an assignment, or a named table field.
    fn is_name_assign(&self) -> bool {
        matches!(&self.peek().kind, TokenKind::Name(name) if !is_keyword(name))
            && matches!(self.peek_at(1).kind, TokenKind::Symbol("="))
    }

    fn accept_name(&mut self, name: &str) -> bool {
        let found = self.is_name(name);
        if found {
            self.next();
        }
        found
    }

    fn accept_symbol(&mut self, symbol: &str) -> bool {
        let found = self.is_symbol(symbol);
        if found {
            self.next();
        }
        found
    }

    fn expect_name(&mut self, name: &str) -> Result<()> {
        if self.accept_name(name) {
            Ok(())
        } else {
            Err(self.unexpected(&format!("'{name}'")))
        }
    }

    fn expect_symbol(&mut self, symbol: &str) -> Result<()> {
        if self.accept_symbol(symbol) {
            Ok(())
        } else {
            Err(self.unexpected(&format!("'{symbol}'")))
        }
    }

    fn identifier(&mut self) -> Result<String> {
        match &self.peek().kind {
            TokenKind::Name(name) if !is_keyword(name) => {
                let name = name.clone();
                self.next();
                Ok(name)
            }
            _ => Err(self.unexpected("a name")),
        }
    }

    fn unexpected(&self, wanted: &str) -> Error {
        let token = self.peek();
        let found = match &token.kind {
            TokenKind::Name(name) => format!("'{name}'"),
            TokenKind::Number(number) => format!("'{number}'"),
            TokenKind::Str(_) => "a string".to_owned(),
            TokenKind::Symbol(symbol) => format!("'{symbol}'"),
            TokenKind::End => "the end of the code".to_owned(),
        };
        Error::at(token.line, format!("{found} where {wanted} goes"))
    }
}

fn is_keyword(name: &str) -> bool {
    matches!(
        name,
        "and"
            | "break"
            | "do"
            | "else"
            | "elseif"
            | "end"
            | "false"
            | "for"
            | "function"
            | "goto"
            | "if"
            | "in"
            | "local"
            | "nil"
            | "not"
            | "or"
            | "repeat"
            | "return"
            | "then"
            | "true"
            | "until"
            | "while"
    )
}

#[cfg(test)]
mod tests;
