//! What the Eventos layer draws for one event: its cells, an NPC's talk badge and where a map
//! change's arrow points.

use super::*;

/// The badge of an NPC's talk section, beside its marker; returns where the marker is.
pub(super) fn talk_badge(
    painter: &egui::Painter,
    map: &OpenMap,
    slot: usize,
    event: &Event,
    to_screen: &impl Fn(Vec2) -> Pos2,
) -> Option<Pos2> {
    let npc = map.overlay.npcs.iter().find(|npc| npc.slot == slot)?;
    let at = to_screen(npc.position?.from);
    let badge = format!("§{}", section_tag(event));
    let galley = painter.layout_no_wrap(badge, egui::FontId::monospace(11.0), event_color(event));
    let rect = Rect::from_min_size(
        at + egui::vec2(8.0, 2.0),
        galley.size() + egui::vec2(6.0, 2.0),
    );
    painter.rect_filled(rect, 2.0, crate::canvas::colors::LABEL_BACK);
    painter.galley(rect.min + egui::vec2(3.0, 1.0), galley, event_color(event));
    Some(at)
}

/// The conditions on a map change's way, for its tooltip.
pub(super) fn jump_tooltip(names: Option<&Names<'_>>, jump: &Jump) -> String {
    let when = if jump.guards.is_empty() {
        text::jump_always().to_owned()
    } else {
        let guards: Vec<String> = jump
            .guards
            .iter()
            .map(|guard| {
                names.map_or_else(
                    || dwe_story::write::expr_text(guard),
                    |n| n.condition(guard),
                )
            })
            .collect();
        format!("{}: {}", text::jump_when(), guards.join(" y "))
    };
    format!(
        "{when}\n{}\n{}",
        dwe_story::events::guards_text(&jump.guards),
        text::jump_hint()
    )
}

/// Which way a map change's arrow points: to the map's exit that leads to the same map, else
/// to the nearest edge of the background.
pub(super) fn jump_direction(
    map: &OpenMap,
    mapper: &Mapper,
    from: Pos2,
    target: &str,
    to_screen: &impl Fn(Vec2) -> Pos2,
) -> egui::Vec2 {
    let exit_label = map
        .overlay
        .exits
        .iter()
        .filter(|exit| {
            exit.target
                .destination()
                .is_some_and(|(id, _)| id == target)
        })
        .find_map(|exit| exit.label);
    let point = match exit_label {
        Some(label) => to_screen(label),
        None => {
            let size = map.background_size();
            let at = mapper
                .view
                .to_background(Vec2::new(from.x, from.y) - screen_origin(mapper, to_screen));
            let edges = [
                (at.x, Vec2::new(0.0, at.y)),
                (size.x - at.x, Vec2::new(size.x, at.y)),
                (at.y, Vec2::new(at.x, 0.0)),
                (size.y - at.y, Vec2::new(at.x, size.y)),
            ];
            let nearest = edges
                .iter()
                .min_by(|a, b| a.0.total_cmp(&b.0))
                .map_or(Vec2::ZERO, |edge| edge.1);
            to_screen(nearest)
        }
    };
    let toward = point - from;
    if toward.length() < 1.0 {
        egui::vec2(1.0, 0.0)
    } else {
        toward.normalized()
    }
}

/// Where the canvas starts on the screen.
fn screen_origin(mapper: &Mapper, to_screen: &impl Fn(Vec2) -> Pos2) -> Vec2 {
    let canvas = mapper.view.to_canvas(Vec2::ZERO);
    let screen = to_screen(Vec2::ZERO);
    Vec2::new(screen.x - canvas.x, screen.y - canvas.y)
}

pub(super) fn project(map: &OpenMap, world: glam::Vec3) -> Option<Vec2> {
    map.camera
        .project_to_background(world)
        .map(|point| point.pixel)
}

/// A group of cells: a light fill, and its outline where a cell has no neighbour of the group.
pub(super) fn draw_group(
    painter: &egui::Painter,
    map: &OpenMap,
    cells: &[Cell],
    color: Color32,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let group: HashSet<Cell> = cells.iter().copied().collect();
    let fill = color.gamma_multiply(0.25);
    let stroke = Stroke::new(1.5, color);
    for &cell in cells {
        let corners = crate::canvas::cell_corners(cell);
        let Some(points) = corners
            .iter()
            .map(|&corner| project(map, corner).map(to_screen))
            .collect::<Option<Vec<Pos2>>>()
        else {
            continue;
        };
        painter.add(egui::Shape::convex_polygon(
            points.clone(),
            fill,
            Stroke::NONE,
        ));
        // The corners go -z edge, +x edge, +z edge, -x edge.
        let neighbours = [
            Cell::new(cell.column, cell.row - 1),
            Cell::new(cell.column + 1, cell.row),
            Cell::new(cell.column, cell.row + 1),
            Cell::new(cell.column - 1, cell.row),
        ];
        for (edge, neighbour) in neighbours.iter().enumerate() {
            if !group.contains(neighbour) {
                painter.line_segment([points[edge], points[(edge + 1) % 4]], stroke);
            }
        }
    }
}
