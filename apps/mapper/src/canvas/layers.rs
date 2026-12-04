//! The map's layers over the background: grid, cells, toilet, doors, NPCs with their paths and
//! exits.

use super::*;

/// The background picture stretched over the map, or a grey box saying there is none.
pub(super) fn draw_background(
    painter: &egui::Painter,
    app: &MapperApp,
    size: Vec2,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let corners = egui::Rect::from_min_max(to_screen(Vec2::ZERO), to_screen(size));
    match app.background_texture() {
        Some(texture) => {
            painter.image(
                texture.id(),
                corners,
                egui::Rect::from_min_max(Pos2::ZERO, Pos2::new(1.0, 1.0)),
                Color32::WHITE,
            );
        }
        None => {
            painter.rect_filled(corners, 0.0, Color32::from_gray(40));
            painter.text(
                corners.center(),
                egui::Align2::CENTER_CENTER,
                text::no_background(),
                egui::FontId::proportional(14.0),
                Color32::GRAY,
            );
        }
    }
}

/// Every layer shown, in drawing order; returns the Eventos layer's map change labels.
pub(super) fn draw_layers(
    painter: &egui::Painter,
    mapper: &Mapper,
    overlay: &MapOverlay,
    to_screen: &impl Fn(Vec2) -> Pos2,
) -> Vec<JumpHit> {
    let layers = mapper.layers;
    if layers.shows(Layer::Grid) {
        for line in &overlay.grid {
            painter.add(Shape::line(
                line.iter().map(|&point| to_screen(point)).collect(),
                Stroke::new(1.0, colors::GRID),
            ));
        }
    }
    draw_cells(painter, mapper, to_screen);
    draw_hover(painter, mapper, to_screen);
    draw_tool_preview(painter, mapper, to_screen);
    if layers.shows(Layer::Toilet) {
        draw_toilet(painter, overlay, to_screen);
    }
    if layers.shows(Layer::Doors) {
        draw_doors(painter, overlay, to_screen);
    }
    draw_npcs(painter, overlay, layers, to_screen);
    if layers.shows(Layer::Exits) {
        draw_exits(painter, overlay, to_screen);
    }
    let hits = if layers.shows(Layer::Events) {
        crate::events::draw(painter, mapper, to_screen)
    } else {
        Vec::new()
    };
    if let Some(at) = selected_point(mapper) {
        painter.circle_stroke(to_screen(at), 10.0, Stroke::new(2.5, colors::SELECTED));
    }
    hits
}

fn draw_toilet(painter: &egui::Painter, overlay: &MapOverlay, to_screen: &impl Fn(Vec2) -> Pos2) {
    let Some([first, second]) = overlay.toilet else {
        return;
    };
    let (first, second) = (to_screen(first), to_screen(second));
    painter.line_segment([first, second], Stroke::new(2.0, colors::TOILET_LINE));
    painter.circle_filled(first, 4.0, colors::TOILET_LINE);
    painter.circle_stroke(second, 6.0, Stroke::new(2.0, colors::TOILET_LINE));
    label(painter, second, text::layer_toilet(), colors::TOILET_LINE);
}

fn draw_doors(painter: &egui::Painter, overlay: &MapOverlay, to_screen: &impl Fn(Vec2) -> Pos2) {
    for door in &overlay.doors {
        let at = draw_arrow(painter, door.position, to_screen, colors::DOOR);
        painter.rect_stroke(
            egui::Rect::from_center_size(at, egui::vec2(10.0, 10.0)),
            1.0,
            Stroke::new(2.0, colors::DOOR),
            egui::StrokeKind::Middle,
        );
        label(
            painter,
            at,
            &format!("P{} m{}", door.slot, door.model_id),
            colors::DOOR,
        );
    }
}

fn draw_npcs(
    painter: &egui::Painter,
    overlay: &MapOverlay,
    layers: LayerSet,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    for npc in &overlay.npcs {
        let Some(position) = npc.position else {
            continue;
        };
        if layers.shows(Layer::Waypoints) {
            draw_waypoints(painter, npc, position.from, to_screen);
        }
        if layers.shows(Layer::Npcs) {
            let at = draw_arrow(painter, position, to_screen, colors::NPC);
            painter.circle_filled(at, 5.0, colors::NPC);
            label(
                painter,
                at,
                &format!("N{} t{} s{}", npc.slot, npc.type_id, npc.script_id),
                colors::NPC,
            );
        }
    }
}

/// An NPC's path from where it stands, numbered, back to its first point.
fn draw_waypoints(
    painter: &egui::Painter,
    npc: &NpcMark,
    from: Vec2,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let mut previous = to_screen(from);
    for (index, &point) in npc.waypoints.iter().enumerate() {
        let at = to_screen(point);
        painter.line_segment([previous, at], Stroke::new(1.0, colors::WAYPOINT));
        painter.add(diamond(at, 4.0, colors::WAYPOINT));
        painter.text(
            at + egui::vec2(5.0, 0.0),
            egui::Align2::LEFT_CENTER,
            format!("{}.{index}", npc.slot),
            egui::FontId::monospace(10.0),
            colors::WAYPOINT,
        );
        previous = at;
    }
    if npc.waypoints.len() > 1 {
        let first = to_screen(npc.waypoints[0]);
        painter.line_segment([previous, first], Stroke::new(1.0, colors::WAYPOINT));
    }
}

fn draw_exits(painter: &egui::Painter, overlay: &MapOverlay, to_screen: &impl Fn(Vec2) -> Pos2) {
    for exit in overlay.exits.iter().filter(|exit| exit.is_used()) {
        if let Some(arrival) = exit.arrival {
            let at = draw_arrow(painter, arrival, to_screen, colors::ARRIVAL);
            painter.circle_stroke(at, 6.0, Stroke::new(2.0, colors::ARRIVAL));
            painter.text(
                at + egui::vec2(0.0, 8.0),
                egui::Align2::CENTER_TOP,
                format!("↓{}", exit.exit),
                egui::FontId::monospace(11.0),
                colors::ARRIVAL,
            );
        }
        if let Some(label_at) = exit.label {
            label(
                painter,
                to_screen(label_at),
                &exit_label(exit.exit, &exit.target),
                colors::EXIT_TEXT,
            );
        }
    }
}
