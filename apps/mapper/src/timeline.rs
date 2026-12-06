//! The open section as a timeline (apps/docs/modules/apps/mapper.md#sequences): a panel under the map
//! with a row per character, the camera, the text, the sound, the waits and the rest, a block per
//! command from its start for its length, and a playhead; over the map, the walks with their
//! steps, the turns, the camera's points and everyone where the playhead has them. The model is
//! `dwe_story::sequence`, placed on the map by `mapper_core::timeline`; every change goes to the
//! model as an Action (one undo step each).
//!
//! With a game connected it plays the section ("Play", or "Play from here" with the
//! code `Mapper::play_from_here` writes), steps it, follows the command the game runs and shows how
//! far the game's characters are from where the model has them.

use std::time::{Duration, Instant};

use dwe_story::edit::StmtPath;
use dwe_story::sequence::{
    Cue, FRAMES_PER_SECOND, Hold, PARTNER, PLAYER, Sequence, Track, frames_operand,
};
use eframe::egui::{self, Align2, Color32, FontId, Pos2, Rect, Sense, Shape, Stroke, StrokeKind};
use glam::{Vec2, Vec3};
use mapper_core::{Action, Mapper, Message, NewCue, SentSection, text};
use mapper_live::{Command, LiveView, StoryRun};

use crate::app::MapperApp;
use crate::canvas::colors;
use crate::live::LivePanel;

mod header;
mod lanes;
mod overlay;
mod play;
#[cfg(test)]
mod tests;

use header::header;
use lanes::lanes;
pub use overlay::draw;
pub use play::tick;
use play::{drift, start_play};

/// The height of a row and of the ruler, in points.
const ROW: f32 = 22.0;
const RULER: f32 = 18.0;
/// The width of the rows' names.
const NAMES: f32 = 96.0;
/// How near a block's right edge a drag changes its frames, in points.
const EDGE_GRAB: f32 = 5.0;
/// How often the story is read while the timeline follows the game.
const READ_EVERY: Duration = Duration::from_millis(250);
/// Game ticks per frame of the original (60 ticks a second, 20 frames).
const TICKS_PER_FRAME: u64 = 3;
/// The length of a facing arrow on the map, in world units.
const FACING: f32 = 80.0;

/// What the panel keeps between frames.
#[derive(Debug)]
pub struct TimelineUi {
    /// Points per frame.
    zoom: f32,
    /// The block whose right edge is dragged, and the frames it shows meanwhile.
    edge: Option<(StmtPath, u32)>,
    /// The section played in the game, and the code sent for it ("from here").
    played: Option<(u16, u16)>,
    sent: Option<SentSection>,
    /// The playhead goes where the game is.
    follow: bool,
    next_read: Option<Instant>,
    /// The statement chosen last frame, to move the playhead when the section editor picks one.
    last_selected: Option<StmtPath>,
    /// The statement the game runs, when it runs the open section.
    game_at: Option<StmtPath>,
}

impl Default for TimelineUi {
    fn default() -> Self {
        Self {
            zoom: 6.0,
            edge: None,
            played: None,
            sent: None,
            follow: false,
            next_read: None,
            last_selected: None,
            game_at: None,
        }
    }
}

/// A row's colour.
fn track_color(track: Track) -> Color32 {
    match track {
        Track::Actor(PLAYER) => colors::LIVE_PLAYER,
        Track::Actor(PARTNER) => colors::LIVE_PARTNER,
        Track::Actor(_) => colors::NPC,
        Track::Camera => Color32::from_rgb(120, 160, 255),
        Track::Text => Color32::from_rgb(140, 220, 140),
        Track::Audio => Color32::from_rgb(200, 150, 255),
        Track::Wait => Color32::from_gray(170),
        Track::Story => Color32::from_gray(120),
    }
}

/// The panel under the map, while a section is open and its timeline shown.
pub fn panel(app: &mut MapperApp, ui: &mut egui::Ui) {
    if !app.mapper.timeline.shown || app.mapper.section.is_none() {
        return;
    }
    let Some(sequence) = app.mapper.sequence() else {
        return;
    };
    let mut actions = Vec::new();
    let mut play = None;
    egui::Panel::bottom("timeline")
        .resizable(true)
        .default_size(250.0)
        .min_size(120.0)
        .show(ui, |ui| {
            header(app, ui, &sequence, &mut actions, &mut play);
            ui.separator();
            egui::ScrollArea::vertical()
                .id_salt("timeline_rows")
                .show(ui, |ui| {
                    ui.horizontal_top(|ui| {
                        names(ui, &sequence);
                        egui::ScrollArea::horizontal()
                            .id_salt("timeline_lanes")
                            .show(ui, |ui| lanes(app, ui, &sequence, &mut actions));
                    });
                });
        });
    for action in actions {
        app.apply(action);
    }
    if let Some(from_here) = play {
        start_play(app, &sequence, from_here);
    }
}

/// A statement's place, as the section editor numbers its lines: `3` or `3.1.2`.
fn path_text(path: &StmtPath) -> String {
    let mut parts: Vec<String> = path
        .blocks
        .iter()
        .flat_map(|(index, block)| [format!("{}", index + 1), format!("{}", block + 1)])
        .collect();
    parts.push(format!("{}", path.index + 1));
    format!("#{}", parts.join("."))
}

/// The rows' names, beside the lanes.
fn names(ui: &mut egui::Ui, sequence: &Sequence) {
    let tracks = sequence.tracks();
    let (rect, _) = ui.allocate_exact_size(
        egui::vec2(NAMES, RULER + ROW * tracks.len() as f32),
        Sense::hover(),
    );
    let painter = ui.painter_at(rect);
    for (row, track) in tracks.iter().enumerate() {
        let y = rect.top() + RULER + ROW * row as f32 + ROW * 0.5;
        painter.text(
            Pos2::new(rect.left() + 4.0, y),
            Align2::LEFT_CENTER,
            text::track_name(*track),
            FontId::proportional(13.0),
            track_color(*track),
        );
    }
}
