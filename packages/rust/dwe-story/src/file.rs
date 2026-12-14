//! A story file: a module (`story/<n>.lua`, as `dwx` writes it) or a story patch
//! (`story/patches/<name>.lua`, apps/docs/modding/story.md#patches-per-section). Both are a few locals,
//! an optional `routines` table with its functions and a returned
//! `{ script = <n>, sections = { [<id>] = ... } }`; a module's sections name its routines, a patch's
//! are functions that get the original section.

use std::collections::{BTreeMap, BTreeSet};

use crate::ast::{Block, Expr, Stmt, StmtKind, TableField, rename_routines, walk_exprs};
use crate::parse::parse_chunk;
use crate::write::write_block;
use crate::{Error, Result};

mod patch;
mod reach;
mod read;

/// The table a file's shared functions live in.
pub const ROUTINES: &str = "routines";

const NO_RETURN: &str = "the file does not return { script = <id>, sections = { ... } }";

/// A function of the `routines` table.
#[derive(Clone, Debug, PartialEq)]
pub struct Routine {
    pub name: String,
    /// The comment lines just above it (`-- section 0x0051`).
    pub leading: Vec<String>,
    pub body: Block,
}

/// What a section runs.
#[derive(Clone, Debug, PartialEq)]
pub enum SectionBody {
    /// A routine of the file (a module: `[0x0051] = routines.at_0040`).
    Routine(String),
    /// A function of its own (a patch: `[0x0051] = function(original) ... end`).
    Function { params: Vec<String>, body: Block },
}

#[derive(Clone, Debug, PartialEq)]
pub struct Section {
    pub id: u16,
    pub body: SectionBody,
}

/// A module or a patch.
#[derive(Clone, Debug, PartialEq)]
pub struct StoryFile {
    /// Header comments and the locals at the top.
    pub preamble: Block,
    /// Whether it has `local routines = {}` (a patch without private routines has not).
    pub has_routines: bool,
    pub routines: Vec<Routine>,
    pub script: u16,
    pub sections: Vec<Section>,
    /// A patch's `rewrites`: they take the place of the module's sections, under every patch's
    /// `sections`.
    pub rewrites: Vec<Section>,
}

/// The locals every generated module and every written patch starts with.
pub const STORY_LOCALS: [(&str, &str); 4] = [
    ("story", "story"),
    ("ENDED", "story.ENDED"),
    ("PLAYER", "story.PLAYER"),
    ("PARTNER", "story.PARTNER"),
];

impl StoryFile {
    pub fn routine(&self, name: &str) -> Option<&Routine> {
        self.routines.iter().find(|routine| routine.name == name)
    }

    pub fn routine_mut(&mut self, name: &str) -> Option<&mut Routine> {
        self.routines
            .iter_mut()
            .find(|routine| routine.name == name)
    }

    pub fn section(&self, id: u16) -> Option<&Section> {
        self.sections.iter().find(|section| section.id == id)
    }

    /// The code a section runs first: its routine's body or its function's.
    pub fn section_block(&self, id: u16) -> Option<&Block> {
        self.body_block(&self.section(id)?.body)
    }

    /// The code a patch's rewrite of a section runs.
    pub fn rewrite_block(&self, id: u16) -> Option<&Block> {
        let rewrite = self.rewrites.iter().find(|rewrite| rewrite.id == id)?;
        self.body_block(&rewrite.body)
    }

    fn body_block<'a>(&'a self, body: &'a SectionBody) -> Option<&'a Block> {
        match body {
            SectionBody::Routine(name) => self.routine(name).map(|routine| &routine.body),
            SectionBody::Function { body, .. } => Some(body),
        }
    }

    /// Writes the file in the emitter's layout.
    pub fn write(&self) -> String {
        let mut out = String::new();
        write_block(&self.preamble, 0, &mut out);
        if self.has_routines || !self.routines.is_empty() {
            out.push_str("\nlocal routines = {}\n");
            for routine in &self.routines {
                out.push('\n');
                for comment in &routine.leading {
                    out.push_str(&format!("-- {comment}\n"));
                }
                out.push_str(&format!("function routines.{}()\n", routine.name));
                write_block(&routine.body, 1, &mut out);
                out.push_str("end\n");
            }
        }
        out.push_str(&format!(
            "\nreturn {{\n  script = {},\n  sections = {{\n",
            self.script
        ));
        write_sections(&self.sections, &mut out);
        if !self.rewrites.is_empty() {
            out.push_str("  },\n  rewrites = {\n");
            write_sections(&self.rewrites, &mut out);
        }
        out.push_str("  },\n}\n");
        out
    }
}

fn write_sections(sections: &[Section], out: &mut String) {
    for section in sections {
        out.push_str(&format!("    [{:#06x}] = ", section.id));
        match &section.body {
            SectionBody::Routine(name) => out.push_str(&format!("routines.{name},\n")),
            SectionBody::Function { params, body } => {
                out.push_str(&format!("function({})\n", params.join(", ")));
                write_block(body, 3, out);
                out.push_str("    end,\n");
            }
        }
    }
}

#[cfg(test)]
pub(crate) mod tests;
