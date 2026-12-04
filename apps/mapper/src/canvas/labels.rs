//! Markers and labels shared by the map's layers.

use super::*;

/// A facing arrow; returns where it starts on the screen.
pub(super) fn draw_arrow(
    painter: &egui::Painter,
    arrow: Arrow,
    to_screen: &impl Fn(Vec2) -> Pos2,
    color: Color32,
) -> Pos2 {
    let from = to_screen(arrow.from);
    let to = to_screen(arrow.to);
    painter.arrow(from, to - from, Stroke::new(2.0, color));
    from
}

pub fn diamond(center: Pos2, radius: f32, color: Color32) -> Shape {
    Shape::convex_polygon(
        vec![
            center + egui::vec2(0.0, -radius),
            center + egui::vec2(radius, 0.0),
            center + egui::vec2(0.0, radius),
            center + egui::vec2(-radius, 0.0),
        ],
        color,
        Stroke::NONE,
    )
}

/// Text on a dark box, above a point.
pub(super) fn label(painter: &egui::Painter, at: Pos2, text: &str, color: Color32) {
    label_at(painter, at, text, color);
}

/// The box of a label above a point.
pub fn label_rect(painter: &egui::Painter, at: Pos2, text: &str, color: Color32) -> egui::Rect {
    let galley = painter.layout_no_wrap(text.to_owned(), egui::FontId::monospace(11.0), color);
    egui::Rect::from_center_size(
        at - egui::vec2(0.0, 14.0),
        galley.size() + egui::vec2(6.0, 2.0),
    )
}

/// Text on a dark box in a rectangle.
pub fn label_in(painter: &egui::Painter, rect: egui::Rect, text: &str, color: Color32) {
    let galley = painter.layout_no_wrap(text.to_owned(), egui::FontId::monospace(11.0), color);
    painter.rect_filled(rect, 2.0, colors::LABEL_BACK);
    painter.galley(rect.min + egui::vec2(3.0, 1.0), galley, color);
}

/// Text on a dark box, above a point; returns its box.
pub fn label_at(painter: &egui::Painter, at: Pos2, text: &str, color: Color32) -> egui::Rect {
    let rect = label_rect(painter, at, text, color);
    label_in(painter, rect, text, color);
    rect
}

/// Text on a dark box that starts at a point (its left middle); returns its box.
pub fn label_left(painter: &egui::Painter, at: Pos2, text: &str, color: Color32) -> egui::Rect {
    let size = label_rect(painter, at, text, color).size();
    let rect = egui::Rect::from_min_size(at - egui::vec2(0.0, size.y * 0.5), size);
    label_in(painter, rect, text, color);
    rect
}
