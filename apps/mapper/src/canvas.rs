//! The map canvas: the background with the layers over it. The primary button works with the
//! tool chosen (select and drag, paint, rectangle, fill, eyedropper; Ctrl+click follows an exit);
//! the right or middle button pans, the wheel (or a pinch) zooms, and a double click with
//! Seleccionar fits the map. A right click (without dragging) opens a menu that adds an NPC there
//! or opens the section of the event under it; with a game connected on the same map, the game's
//! characters are drawn where they are now, and the menu also puts the player there or tests an
//! exit. The Eventos layer is drawn by [`crate::events`].

use dwe_map::world::{self, Cell};
use dwe_map::{CellKind, TriggerBand};
use eframe::egui::{self, Color32, PointerButton, Pos2, Shape, Stroke};
use glam::Vec2;
use mapper_core::overlay::{Arrow, NpcMark};
use mapper_core::tools::Drag;
use mapper_core::{
    Action, ExitTarget, Layer, LayerSet, MapOverlay, Mapper, Modifiers, NewCue, Selection, Tool,
    text,
};

use crate::app::MapperApp;
use crate::events::JumpHit;

mod cells;
mod context;
mod input;
mod labels;
mod layers;
mod live;

pub use cells::{cell_corners, exit_label};
use cells::{draw_cells, draw_hover, draw_tool_preview, selected_point};
pub use context::ContextPoint;
use context::{context_menu, context_point};
use input::handle_input;
pub use labels::{diamond, label_at, label_in, label_left, label_rect};
use labels::{draw_arrow, label};
use layers::{draw_background, draw_layers};
use live::draw_live;

/// How fast the wheel zooms: the factor per pixel of scroll.
const WHEEL_ZOOM: f32 = 0.0015;

/// The zoom the wheel or a pinch asks for this frame, if any.
pub fn wheel_zoom(ui: &egui::Ui) -> Option<f32> {
    let (scroll, pinch) = ui.input(|input| (input.smooth_scroll_delta.y, input.zoom_delta()));
    let factor = pinch * (scroll * WHEEL_ZOOM).exp();
    ((factor - 1.0).abs() > 1e-4).then_some(factor)
}

pub mod colors {
    use eframe::egui::Color32;

    pub const WALL: Color32 = Color32::from_rgba_premultiplied(110, 20, 20, 110);
    pub const STEP: Color32 = Color32::from_rgba_premultiplied(130, 110, 0, 130);
    pub const CONFIRM: Color32 = Color32::from_rgba_premultiplied(0, 100, 130, 130);
    pub const EXIT: Color32 = Color32::from_rgba_premultiplied(0, 130, 40, 140);
    pub const TOILET: Color32 = Color32::from_rgba_premultiplied(100, 40, 130, 140);
    pub const OTHER: Color32 = Color32::from_rgba_premultiplied(90, 90, 90, 120);
    pub const GRID: Color32 = Color32::from_rgba_premultiplied(40, 40, 40, 60);
    pub const EXIT_TEXT: Color32 = Color32::from_rgb(140, 255, 160);
    pub const ARRIVAL: Color32 = Color32::from_rgb(120, 255, 140);
    pub const NPC: Color32 = Color32::from_rgb(255, 170, 60);
    pub const WAYPOINT: Color32 = Color32::from_rgb(255, 220, 140);
    pub const DOOR: Color32 = Color32::from_rgb(200, 150, 100);
    pub const TOILET_LINE: Color32 = Color32::from_rgb(210, 140, 255);
    pub const HOVER: Color32 = Color32::WHITE;
    pub const LABEL_BACK: Color32 = Color32::from_rgba_premultiplied(0, 0, 0, 170);
    pub const SELECTED: Color32 = Color32::from_rgb(80, 200, 255);
    pub const PREVIEW: Color32 = Color32::from_rgba_premultiplied(40, 120, 160, 70);
    pub const LIVE_PLAYER: Color32 = Color32::from_rgb(90, 230, 255);
    pub const LIVE_PARTNER: Color32 = Color32::from_rgb(255, 120, 220);
    pub const LIVE_NPC: Color32 = Color32::from_rgb(255, 255, 120);
    pub const LIVE_VIEW: Color32 = Color32::from_rgb(90, 230, 255);
}

/// The length of a live character's facing arrow, in world units.
const LIVE_ARROW: f32 = 90.0;

pub fn show(app: &mut MapperApp, ui: &mut egui::Ui) {
    let (response, painter) =
        ui.allocate_painter(ui.available_size(), egui::Sense::click_and_drag());
    app.canvas_rect = Some(response.rect);
    handle_input(app, ui, &response);

    let painter = painter.with_clip_rect(response.rect);
    let mapper = &app.mapper;
    let Some(map) = &mapper.map else {
        painter.text(
            response.rect.center(),
            egui::Align2::CENTER_CENTER,
            crate::app::status_text(mapper),
            egui::FontId::proportional(16.0),
            Color32::GRAY,
        );
        return;
    };
    let origin = response.rect.min;
    let to_screen = |background: Vec2| {
        let canvas = mapper.view.to_canvas(background);
        Pos2::new(origin.x + canvas.x, origin.y + canvas.y)
    };
    draw_background(&painter, app, map.background_size(), &to_screen);
    let hits = draw_layers(&painter, mapper, &map.overlay, &to_screen);
    if mapper.layers.shows(Layer::Live) {
        draw_live(&painter, &app.live, mapper, &to_screen);
    }
    crate::timeline::draw(&painter, app, &to_screen);
    crate::events::click(app, &response, &hits);
    if let Some(action) = context_menu(app, &response) {
        app.apply(action);
    }
}
