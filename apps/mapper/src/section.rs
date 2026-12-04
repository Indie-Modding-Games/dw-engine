//! The section editor: a window with the code of the section open (or of a routine of its file)
//! as a list of statements in words to select, change, move and delete, the fields of the
//! statement selected, a palette of commands to add, and the Lua itself in a tab. Every change
//! goes to the model as `Action::EditStory` (one undo step), into the target pack's draft of the
//! script.

use dwe_story::commands::{self, Flow, OperandKind};
use dwe_story::describe::Names;
use dwe_story::edit::{self, SimpleCondition, StmtPath};
use dwe_story::parse::{parse_chunk, parse_expr};
use dwe_story::write::{block_text, expr_text, is_link};
use dwe_story::{BinOp, Block, Event, Expr, Stmt, StmtKind};
use eframe::egui;
use mapper_core::{Action, Mapper, OpenSection, StoryEdit, text};

use crate::app::MapperApp;
use crate::inspector::grouped;

mod fields;
mod operands;
mod palette;
mod structure;

use fields::fields;
use operands::operands;
use palette::{lua, palette};
use structure::{insertion_point, structure};

/// How many map ids the map picker lists at once.
const MOST_LISTED_MAPS: usize = 200;
/// The longest dialogue line a statement's line shows.
const LINE_PREVIEW: usize = 60;
/// The indent of a nested block in the list, in pixels.
const INDENT: f32 = 16.0;
/// The highest trigger or variable number the fields offer.
const MOST_STORY_NUMBER: i64 = u16::MAX as i64;

/// The editor's tabs.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
enum Tab {
    #[default]
    Structure,
    Lua,
}

/// A text field of the statement selected.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Field {
    Operand(usize),
    Condition(usize),
}

/// What the section editor keeps between frames.
#[derive(Debug, Default)]
pub struct SectionUi {
    tab: Tab,
    palette_filter: String,
    /// Whether the palette inserts into the selected statement's block.
    inside: bool,
    /// The Lua tab's text, and the code it was loaded from.
    lua: String,
    lua_base: String,
    /// A field being typed: the statement, the field and the text so far.
    typing: Option<(StmtPath, Field, String)>,
    /// The dialogue line being typed: its key and text.
    line: Option<(String, String)>,
    /// The text that narrows the map picker.
    map_filter: String,
}

impl SectionUi {
    /// The text a field shows: what is being typed in it, or its value.
    fn typed(&self, path: &StmtPath, field: Field, current: &str) -> String {
        match &self.typing {
            Some((known, typed_field, typed)) if known == path && *typed_field == field => {
                typed.clone()
            }
            _ => current.to_owned(),
        }
    }

    /// A Lua expression typed into a field: the error while it does not parse, and the new
    /// expression once the field is left changed.
    fn expr_field(
        &mut self,
        ui: &mut egui::Ui,
        path: &StmtPath,
        field: Field,
        value: &Expr,
        width: f32,
    ) -> Option<Expr> {
        let current = expr_text(value);
        let mut typed = self.typed(path, field, &current);
        let response = ui.add(
            egui::TextEdit::singleline(&mut typed)
                .code_editor()
                .hint_text(text::expr_hint())
                .desired_width(width),
        );
        if response.changed() {
            self.typing = Some((path.clone(), field, typed.clone()));
        }
        let parsed = parse_expr(&typed);
        if let Err(error) = &parsed {
            ui.colored_label(egui::Color32::LIGHT_RED, text::lua_error(error));
        }
        if !response.lost_focus() {
            return None;
        }
        self.typing = None;
        parsed.ok().filter(|_| typed != current)
    }
}

/// What the editor's parts read.
struct Context<'a> {
    mapper: &'a Mapper,
    names: Names<'a>,
    open: &'a OpenSection,
}

/// The editor's window, while a section is open.
pub fn show(app: &mut MapperApp, ctx: &egui::Context) {
    let Some(open) = app.mapper.section.clone() else {
        return;
    };
    let mut actions = Vec::new();
    let mut test = None;
    let mut window_open = true;
    let title = format!(
        "{} · {}",
        text::section_editor(),
        text::section_name(open.script, open.section)
    );
    let connected = app.live.is_connected();
    let mut window = egui::Window::new(title)
        .id(egui::Id::unique("section_editor"))
        .open(&mut window_open)
        .default_pos([250.0, 110.0])
        .default_size([620.0, 700.0]);
    // Above the timeline while it shows.
    if app.mapper.timeline.shown
        && let Some(canvas) = app.canvas_rect
    {
        let screen = ctx.content_rect();
        window = window.constrain_to(egui::Rect::from_min_max(
            screen.min,
            egui::pos2(screen.max.x, canvas.bottom()),
        ));
    }
    window.show(ctx, |ui| {
        let mapper = &app.mapper;
        let Some(names) = crate::events::names(mapper) else {
            return;
        };
        let context = Context {
            mapper,
            names,
            open: &open,
        };
        let state = &mut app.section_ui;
        header(&context, ui, connected, &mut actions, &mut test);
        ui.horizontal(|ui| {
            for (tab, label) in [
                (Tab::Structure, text::tab_structure()),
                (Tab::Lua, text::tab_lua()),
            ] {
                if ui.selectable_label(state.tab == tab, label).clicked() {
                    state.tab = tab;
                }
            }
        });
        ui.separator();
        match state.tab {
            Tab::Structure => structure(&context, state, ui, &mut actions),
            Tab::Lua => lua(&context, state, ui, &mut actions),
        }
    });
    if !window_open {
        actions.push(Action::CloseSection);
    }
    for action in actions {
        app.apply(action);
    }
    if let Some(event) = test {
        crate::probe::ask(app, &event);
    }
}

/// The events of the map shown that run the open section.
fn events_of<'a>(context: &Context<'a>) -> Vec<&'a Event> {
    context
        .mapper
        .events()
        .iter()
        .filter(|event| {
            event.script == context.open.script && event.section == context.open.section
        })
        .collect()
}

/// Who gives the section, what runs it, and the buttons for the whole section.
fn header(
    context: &Context<'_>,
    ui: &mut egui::Ui,
    connected: bool,
    actions: &mut Vec<Action>,
    test: &mut Option<Event>,
) {
    let mapper = context.mapper;
    let origin = mapper.open_origin();
    let events = events_of(context);
    let kinds: Vec<String> = events
        .iter()
        .map(|event| text::event_kind(event.kind))
        .collect();
    if mapper.current_target().is_none() {
        ui.colored_label(egui::Color32::YELLOW, text::section_no_target());
    }
    ui.horizontal_wrapped(|ui| {
        ui.strong(text::origin(origin.as_deref()));
        if !kinds.is_empty() {
            ui.label(format!("· {}", kinds.join(", ")));
        }
    });
    ui.horizontal_wrapped(|ui| {
        if let Some(routine) = &context.open.routine {
            ui.monospace(format!("{} {routine}", text::routine()));
            if ui.button(text::back_to_section()).clicked() {
                actions.push(Action::OpenRoutine(None));
            }
        }
        if origin.is_some()
            && ui
                .button(text::revert_section())
                .on_hover_text(text::revert_section_hint())
                .clicked()
        {
            actions.push(Action::EditStory(StoryEdit::Revert));
        }
        let shown = mapper.timeline.shown;
        if ui
            .selectable_label(shown, text::timeline())
            .on_hover_text(text::timeline_hint())
            .clicked()
        {
            actions.push(Action::ShowTimeline(!shown));
        }
        if let Some(event) = events.first()
            && ui
                .add_enabled(connected, egui::Button::new(text::test_title()))
                .on_disabled_hover_text(text::test_event_offline())
                .clicked()
        {
            *test = Some((*event).clone());
        }
    });
}

/// A dialogue line, short, in quotes; the key when there is no line.
fn quoted(line: Option<&str>, key: &str) -> String {
    let Some(line) = line else {
        return key.to_owned();
    };
    let line = line.replace('\n', " ");
    let short: String = line.chars().take(LINE_PREVIEW).collect();
    let more = if line.chars().count() > LINE_PREVIEW {
        "…"
    } else {
        ""
    };
    format!("«{short}{more}»")
}

/// A statement in one line: as the descriptions say it, but a text box shows its line as edited.
fn stmt_line(context: &Context<'_>, stmt: &Stmt) -> String {
    if let StmtKind::Call(call) = &stmt.kind
        && let Some(("show_textbox", [Expr::Str(key)])) = call.story_call_name()
    {
        let label = commands::command("show_textbox").map_or("show_textbox", |c| c.label());
        return format!("{label}: {}", quoted(context.mapper.text_of(key), key));
    }
    context.names.stmt(stmt)
}

/// The routine a statement runs (a call, a `return` into it or a call that may end the script).
fn routine_of(stmt: &Stmt) -> Option<&str> {
    if let Some(name) = is_link(&stmt.kind) {
        return Some(name);
    }
    match &stmt.kind {
        StmtKind::Call(call) => call.routine_call_name(),
        StmtKind::Return(values) => match values.as_slice() {
            [call] => call.routine_call_name(),
            _ => None,
        },
        _ => None,
    }
}

#[cfg(test)]
mod tests;
