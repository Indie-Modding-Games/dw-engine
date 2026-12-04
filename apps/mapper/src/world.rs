//! The World view: every map as a node, coloured by its area, with the exits (lines) and script
//! warps (dashed) between them, the checks as badges and in a side list, and the game's map and
//! trail when a game is linked. Maps are dragged to new places, double-clicked to open, and
//! connected by dragging from one to another with Shift (or the right button).

use std::collections::{BTreeMap, BTreeSet};

use eframe::egui::{self, Color32, Pos2, Rect, Shape, Stroke, Vec2};
use mapper_core::{Action, Connect, EdgeKind, Selection, Severity, WorldEdge, WorldGraph, text};

use crate::app::MapperApp;

mod canvas;
mod connect;
mod draw;
mod gestures;
mod links;
mod panels;

use canvas::{HoveredLink, Scene, canvas};
pub use connect::connect_window;
use connect::free_exit;
use gestures::clicks;
use links::{distance_to_polyline, draw_link, edge_shown, edge_tooltip, link_points, links};
use panels::{checks_panel, matches, toolbar};

const NODE_RADIUS: f32 = 7.0;
/// The zoom from which every map shows its name.
const LABEL_ZOOM: f32 = 0.9;
const WHEEL_ZOOM: f32 = 0.0015;

/// What the view keeps between frames.
#[derive(Debug)]
pub struct WorldUi {
    /// Whether the central area shows the world instead of the map.
    pub shown: bool,
    zoom: f32,
    pan: Vec2,
    /// Fits the graph into the view on the next frame.
    fit: bool,
    pub search: String,
    hidden_areas: BTreeSet<i32>,
    pub show_exits: bool,
    pub show_scripts: bool,
    show_errors: bool,
    show_warnings: bool,
    show_notes: bool,
    /// A map being dragged to a new place, and where it is now.
    moving: Option<(String, glam::Vec2)>,
    /// A drag from a map toward another one, to connect them.
    linking: Option<String>,
    /// The connection being set up: the two maps, their exits and both ways or not.
    pub connect: Option<ConnectForm>,
    /// The map picked last (a click or the checks list).
    selected: Option<String>,
    /// A map to centre and pick once the layout is known (`--world --map <id>`).
    focus: Option<String>,
}

impl Default for WorldUi {
    fn default() -> Self {
        Self {
            shown: false,
            zoom: 1.0,
            pan: Vec2::ZERO,
            fit: true,
            search: String::new(),
            hidden_areas: BTreeSet::new(),
            show_exits: true,
            show_scripts: true,
            show_errors: true,
            show_warnings: true,
            show_notes: false,
            moving: None,
            linking: None,
            connect: None,
            selected: None,
            focus: None,
        }
    }
}

impl WorldUi {
    pub fn showing(shown: bool) -> Self {
        Self {
            shown,
            ..Self::default()
        }
    }

    /// Centres the view on a map, close up, and picks it.
    pub fn focus_on(&mut self, map: String) {
        self.focus = Some(map);
    }
}

/// The "connect" window.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ConnectForm {
    pub from: String,
    pub exit: i32,
    pub to: String,
    pub to_exit: i32,
    pub back: bool,
}

/// The zoom of a map the view was asked to centre on.
const FOCUS_ZOOM: f32 = 1.6;

/// An area's colour: hues a golden angle apart.
pub fn area_color(area: i32) -> Color32 {
    let hue = (area.max(0) as f32 * 0.618_034).fract();
    let color = egui::ecolor::Hsva::new(hue, 0.55, 0.85, 1.0);
    Color32::from(color)
}

fn severity_color(severity: Severity) -> Color32 {
    match severity {
        Severity::Error => Color32::from_rgb(235, 70, 60),
        Severity::Warning => Color32::from_rgb(240, 170, 40),
        Severity::Info => Color32::from_rgb(120, 160, 230),
    }
}

/// The screen place of a graph point and back.
#[derive(Clone, Copy)]
struct Frame {
    centre: Pos2,
    pan: Vec2,
    zoom: f32,
}

impl Frame {
    fn to_screen(self, point: glam::Vec2) -> Pos2 {
        self.centre + self.pan + Vec2::new(point.x, point.y) * self.zoom
    }

    fn to_graph(self, pos: Pos2) -> glam::Vec2 {
        let local = (pos - self.centre - self.pan) / self.zoom;
        glam::Vec2::new(local.x, local.y)
    }
}

pub fn show(app: &mut MapperApp, ui: &mut egui::Ui) {
    if app.mapper.content.is_none() {
        ui.centered_and_justified(|ui| ui.label(text::no_content()));
        return;
    }
    if app.mapper.refresh_world() {
        app.world_ui.fit |= app.world_ui.moving.is_none() && app.world_ui.zoom == 1.0;
    }
    toolbar(app, ui);
    checks_panel(app, ui);
    canvas(app, ui);
}
