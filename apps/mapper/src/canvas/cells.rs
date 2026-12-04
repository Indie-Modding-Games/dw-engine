//! The cells, the hovered cell, the tool's preview and the selection's point.

use super::*;

/// Where the selection is drawn: an exit's arrival, an NPC, a point of its path, a door or a
/// toilet point.
pub(super) fn selected_point(mapper: &Mapper) -> Option<Vec2> {
    let overlay = &mapper.map.as_ref()?.overlay;
    match mapper.selection? {
        Selection::Exit(exit) => overlay
            .exits
            .iter()
            .find(|mark| mark.exit == exit)?
            .arrival
            .map(|arrow| arrow.from),
        Selection::Npc(slot) => overlay
            .npcs
            .iter()
            .find(|npc| npc.slot == slot)?
            .position
            .map(|arrow| arrow.from),
        Selection::Waypoint { slot, part } => {
            let npc = overlay.npcs.iter().find(|npc| npc.slot == slot)?;
            let index = npc.parts.iter().position(|&known| known == part)?;
            npc.waypoints.get(index).copied()
        }
        Selection::Door(slot) => overlay
            .doors
            .iter()
            .find(|door| door.slot == slot)
            .map(|door| door.position.from),
        Selection::Toilet(index) => overlay.toilet.map(|points| points[index.min(1)]),
    }
}

/// What the tool will paint: the brush under the cursor, or the rectangle being dragged.
pub(super) fn draw_tool_preview(
    painter: &egui::Painter,
    mapper: &Mapper,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let Some(map) = &mapper.map else { return };
    let region = match (mapper.drag, mapper.tool, mapper.hover) {
        (Some(Drag::Rectangle { from, to }), _, _) => Some((from, to)),
        (None, Tool::Brush, Some(hover)) => {
            let half = mapper.brush_size / 2;
            let cell = hover.cell;
            Some((
                Cell::new(cell.column - half, cell.row - half),
                Cell::new(cell.column + half, cell.row + half),
            ))
        }
        _ => None,
    };
    let Some((from, to)) = region else { return };
    let min = Cell::new(from.column.min(to.column), from.row.min(to.row));
    let max = Cell::new(from.column.max(to.column), from.row.max(to.row));
    let low = world::cell_min(min);
    let high = world::cell_min(max) + glam::Vec3::new(world::CELL_SIZE, 0.0, world::CELL_SIZE);
    let corners = [
        low,
        glam::Vec3::new(high.x, 0.0, low.z),
        high,
        glam::Vec3::new(low.x, 0.0, high.z),
    ];
    let points: Option<Vec<Pos2>> = corners
        .iter()
        .map(|&corner| {
            map.camera
                .project_to_background(corner)
                .map(|point| to_screen(point.pixel))
        })
        .collect();
    if let Some(points) = points {
        painter.add(Shape::convex_polygon(
            points,
            colors::PREVIEW,
            Stroke::new(1.5, colors::SELECTED),
        ));
    }
}

/// The text of an exit: its number and where it leads.
pub fn exit_label(exit: i32, target: &ExitTarget) -> String {
    match target {
        ExitTarget::Map { id, exit: to } => format!("{exit} → {id}:{to}"),
        ExitTarget::Fallback { id, exit: to } => format!("{exit} → {id}:{to} (?)"),
        ExitTarget::Conflict => format!("{exit} → {}", text::conflict()),
        ExitTarget::Nowhere => format!("{exit} → {}", text::nowhere()),
    }
}

/// The fill of a cell, or None when its layer is hidden.
fn cell_color(mapper: &Mapper, kind: CellKind, band: Option<TriggerBand>) -> Option<Color32> {
    let layers = mapper.layers;
    match kind {
        CellKind::Free => None,
        CellKind::Blocked => layers.shows(Layer::Walls).then_some(colors::WALL),
        CellKind::Trigger(_) => {
            let color = match band? {
                TriggerBand::Step => colors::STEP,
                TriggerBand::Confirm => colors::CONFIRM,
                TriggerBand::Exit(_) => colors::EXIT,
                TriggerBand::Toilet => colors::TOILET,
                TriggerBand::Other => colors::OTHER,
            };
            let shown = layers.shows(Layer::Triggers)
                || (matches!(band, Some(TriggerBand::Exit(_))) && layers.shows(Layer::Exits));
            shown.then_some(color)
        }
    }
}

/// Every non-free cell as one mesh.
pub(super) fn draw_cells(
    painter: &egui::Painter,
    mapper: &Mapper,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let Some(map) = &mapper.map else { return };
    let mut mesh = egui::Mesh::default();
    for shape in &map.overlay.cells {
        let Some(color) = cell_color(mapper, shape.kind, shape.band) else {
            continue;
        };
        let first = mesh.vertices.len() as u32;
        for corner in shape.quad {
            mesh.colored_vertex(to_screen(corner), color);
        }
        mesh.add_triangle(first, first + 1, first + 2);
        mesh.add_triangle(first, first + 2, first + 3);
    }
    painter.add(Shape::mesh(mesh));
}

/// The outline of the cell under the cursor.
pub(super) fn draw_hover(
    painter: &egui::Painter,
    mapper: &Mapper,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let (Some(map), Some(hover)) = (&mapper.map, mapper.hover) else {
        return;
    };
    if !hover.cell.is_inside() {
        return;
    }
    let corners = cell_corners(hover.cell);
    let points: Option<Vec<Pos2>> = corners
        .iter()
        .map(|&corner| {
            map.camera
                .project_to_background(corner)
                .map(|point| to_screen(point.pixel))
        })
        .collect();
    if let Some(points) = points {
        painter.add(Shape::closed_line(points, Stroke::new(1.5, colors::HOVER)));
    }
}

/// The corners of a cell on the ground: -z edge first, then +x, +z and -x.
pub fn cell_corners(cell: Cell) -> [glam::Vec3; 4] {
    let min = world::cell_min(cell);
    let size = world::CELL_SIZE;
    [
        min,
        min + glam::Vec3::new(size, 0.0, 0.0),
        min + glam::Vec3::new(size, 0.0, size),
        min + glam::Vec3::new(0.0, 0.0, size),
    ]
}
