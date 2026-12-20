//! The story's commands for people: each `story.<name>` the interpreter runs, its operands and a
//! label in English and Spanish (packages/formats/src/script/ScriptDisassembly.cpp names the operands; the story API
//! renames a few, apps/docs/modding/story.md#names). The editor's palette and its forms come from
//! here, and so does the comment the emitter writes after a call of two or more operands.

/// What an operand is, so the editor can show and pick it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum OperandKind {
    /// A number.
    Number,
    /// An entity: `PLAYER`, `PARTNER` or an NPC slot.
    Entity,
    Trigger,
    Var,
    /// A text key (`story_<n>.text.<offset>`).
    Text,
    /// A map by its original index.
    Map,
    /// An exit of a map (0-9).
    Exit,
    /// A section of the map's script (255: none).
    Section,
    /// A script id.
    Script,
    Item,
    /// A species by its id (`"agum"`), or by its number on the disc in an older module.
    Species,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Operand {
    pub name: &'static str,
    pub kind: OperandKind,
}

/// How a command ends the flow, for the editor's palette.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Flow {
    Plain,
    /// `return story.<name>(...)`: a map change or a jump to another script.
    Ends,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Command {
    /// The name in `story`.
    pub name: &'static str,
    /// The label in English; [`Command::label`] gives the one in the current language.
    pub label_en: &'static str,
    /// The label in Spanish.
    pub label_es: &'static str,
    pub operands: &'static [Operand],
    pub flow: Flow,
    /// Whether the palette offers it (the rest show and edit but are rare or for the engine).
    pub palette: bool,
}

const fn op(name: &'static str, kind: OperandKind) -> Operand {
    Operand { name, kind }
}

const fn n(name: &'static str) -> Operand {
    op(name, OperandKind::Number)
}

const ENTITY: Operand = op("entity", OperandKind::Entity);
const TARGET_ENTITY: Operand = op("target_entity", OperandKind::Entity);
const TRIGGER: Operand = op("trigger", OperandKind::Trigger);
const VAR: Operand = op("var", OperandKind::Var);
const ITEM: Operand = op("item", OperandKind::Item);
const SPECIES: Operand = op("species", OperandKind::Species);

const fn cmd(
    name: &'static str,
    label_en: &'static str,
    label_es: &'static str,
    operands: &'static [Operand],
    palette: bool,
) -> Command {
    Command {
        name,
        label_en,
        label_es,
        operands,
        flow: Flow::Plain,
        palette,
    }
}

const fn ends(
    name: &'static str,
    label_en: &'static str,
    label_es: &'static str,
    operands: &'static [Operand],
) -> Command {
    Command {
        name,
        label_en,
        label_es,
        operands,
        flow: Flow::Ends,
        palette: true,
    }
}

use OperandKind as K;

mod actors;
mod objects_and_stats;
mod talk_and_state;
mod timing_and_sound;
mod world;

/// Every command in the palette's order (the common ones first), in groups by theme.
const GROUPS: &[&[Command]] = &[
    talk_and_state::COMMANDS,
    timing_and_sound::COMMANDS,
    actors::COMMANDS,
    objects_and_stats::COMMANDS,
    world::COMMANDS,
];

/// Every command, in the palette's order.
pub fn commands() -> impl Iterator<Item = &'static Command> {
    GROUPS.iter().flat_map(|group| group.iter())
}

/// The reads a condition can test, with their operands; the comparison goes after (`>= 1`)
/// except for the yes/no ones.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Read {
    pub name: &'static str,
    /// The label in English; [`Command::label`] gives the one in the current language.
    pub label_en: &'static str,
    /// The label in Spanish.
    pub label_es: &'static str,
    pub operand: Option<OperandKind>,
    /// Whether it is a yes/no test (no comparison).
    pub boolean: bool,
}

pub const READS: &[Read] = &[
    Read {
        name: "trigger",
        label_en: "trigger",
        label_es: "disparador",
        operand: Some(K::Trigger),
        boolean: true,
    },
    Read {
        name: "var",
        label_en: "variable",
        label_es: "variable",
        operand: Some(K::Var),
        boolean: false,
    },
    Read {
        name: "items",
        label_en: "items",
        label_es: "objetos",
        operand: Some(K::Item),
        boolean: false,
    },
    Read {
        name: "money",
        label_en: "money",
        label_es: "dinero",
        operand: None,
        boolean: false,
    },
    Read {
        name: "stat",
        label_en: "stat",
        label_es: "atributo",
        operand: Some(K::Number),
        boolean: false,
    },
    Read {
        name: "cards",
        label_en: "cards",
        label_es: "cartas",
        operand: Some(K::Number),
        boolean: false,
    },
    Read {
        name: "knows_move",
        label_en: "knows the move",
        label_es: "sabe la técnica",
        operand: Some(K::Number),
        boolean: true,
    },
    Read {
        name: "has_condition",
        label_en: "has the condition",
        label_es: "tiene el estado",
        operand: Some(K::Number),
        boolean: true,
    },
];

impl Read {
    /// The label in the current language.
    pub fn label(&self) -> &'static str {
        crate::language::pick(self.label_en, self.label_es)
    }
}

pub fn command(name: &str) -> Option<&'static Command> {
    commands().find(|command| command.name == name)
}

pub fn read(name: &str) -> Option<&'static Read> {
    READS.iter().find(|read| read.name == name)
}

impl Command {
    /// The label in the current language.
    pub fn label(&self) -> &'static str {
        crate::language::pick(self.label_en, self.label_es)
    }

    /// The comment the emitter writes after a call: the operand names, for two or more.
    pub fn hint(&self) -> Option<String> {
        (self.operands.len() >= 2).then(|| {
            self.operands
                .iter()
                .map(|operand| operand.name)
                .collect::<Vec<_>>()
                .join(", ")
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn names_are_unique_and_hints_match_the_emitter() {
        let mut names: Vec<_> = commands().map(|c| c.name).collect();
        names.sort_unstable();
        names.dedup();
        assert_eq!(names.len(), commands().count());
        assert_eq!(command("set_var").unwrap().hint().unwrap(), "var, value");
        assert_eq!(
            command("entity_walk_to").unwrap().hint().unwrap(),
            "entity, x, z, animation, unknown07"
        );
        assert_eq!(command("show_textbox").unwrap().hint(), None);
    }
}
