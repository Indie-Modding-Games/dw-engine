//! The story's events of the map shown: the Eventos layer on the canvas (the cells that run a
//! section, the NPCs' talk sections and the map changes the sections make) and the events panel.
//! A click on an event opens its section in the section editor; a click on a map change opens
//! the map it leads to.

use std::collections::HashSet;

use dwe_map::world::{self, Cell};
use dwe_story::describe::Names;
use dwe_story::events::Jump;
use dwe_story::{Event, EventKind};
use eframe::egui::{self, Color32, Pos2, Rect, Stroke};
use glam::Vec2;
use mapper_core::{Action, Layer, Mapper, OpenMap, Selection, Tool, text};

use crate::app::MapperApp;

mod layer;
mod marks;
mod open;
mod panel;

pub use layer::draw;
use marks::{draw_group, jump_direction, jump_tooltip, project, talk_badge};
pub use open::{click, event_at, open_event};
#[cfg(test)]
use panel::matches_filter;
pub use panel::panel;

/// Below this zoom the layer draws the cells but not their labels.
const LABEL_ZOOM: f32 = 0.45;
/// The longest a map change's arrow gets, in screen pixels.
const JUMP_ARROW: f32 = 90.0;
/// The gap between stacked labels.
const STACK_GAP: f32 = 18.0;
/// How far inside the canvas's edges a map change's label stays.
const JUMP_MARGIN: f32 = 40.0;
/// Map change arrows that end this near each other (screen pixels) share one label.
const PILE_RADIUS: f32 = 6.0;
/// The most map changes a shared label's tooltip lists.
const MOST_PILE_LINES: usize = 12;

pub mod colors {
    use eframe::egui::Color32;

    pub const STEP: Color32 = Color32::from_rgb(255, 215, 70);
    pub const CONFIRM: Color32 = Color32::from_rgb(90, 200, 255);
    pub const MISSING: Color32 = Color32::from_rgb(255, 110, 70);
    pub const TALK: Color32 = Color32::from_rgb(255, 190, 120);
    pub const JUMP: Color32 = Color32::from_rgb(205, 165, 255);
    pub const ENTRY: Color32 = Color32::from_rgb(200, 230, 200);
}

/// What the story's descriptions look names up in, while content is open.
pub fn names(mapper: &Mapper) -> Option<Names<'_>> {
    let content = mapper.content.as_ref()?;
    Some(Names {
        story: &mapper.story_names,
        texts: &mapper.story.texts,
        maps: &content.table,
    })
}

/// The colour of an event: by kind, or the warning colour when its section is missing.
pub fn event_color(event: &Event) -> Color32 {
    if !event.exists {
        return colors::MISSING;
    }
    match event.kind {
        EventKind::Step => colors::STEP,
        EventKind::Confirm => colors::CONFIRM,
        EventKind::Talk { .. } => colors::TALK,
        EventKind::MapEntry | EventKind::MapLoaded => colors::ENTRY,
    }
}

/// An event's section as its label shows it: `0x33`, with `*` when a patch gives it.
fn section_tag(event: &Event) -> String {
    let patched = if event.patched_by.is_some() { "*" } else { "" };
    format!("{:#04x}{patched}", event.section)
}

/// A map change label on the canvas, to click.
pub struct JumpHit {
    pub rect: Rect,
    pub map: String,
    pub exit: i32,
    pub tooltip: String,
}

#[cfg(test)]
mod tests;
