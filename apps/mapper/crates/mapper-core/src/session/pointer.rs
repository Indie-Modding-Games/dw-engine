//! The pointer on the canvas: hovering, picking a marker and the drag that moves it.

use super::*;

impl Mapper {
    pub(super) fn hover_at(&self, canvas: Vec2) -> Option<Hover> {
        let map = self.map.as_ref()?;
        let background = self.view.to_background(canvas);
        let world = map.camera.ground_at_background(background, 0.0)?;
        let cell = world::cell_at(world);
        let value = map.document.collision.value(cell);
        let kind = map.document.collision.kind(cell);
        let band = match kind {
            CellKind::Trigger(value) => Some(self.bands.band(value)),
            _ => None,
        };
        Some(Hover {
            background,
            world,
            cell,
            value,
            kind,
            band,
        })
    }
    pub(super) fn exit_under(&self, canvas: Vec2) -> Option<i32> {
        let hover = self.hover_at(canvas)?;
        let map = self.map.as_ref()?;
        if !hover.cell.is_inside() {
            return None;
        }
        map.overlay
            .exit_at(hover.value, &self.bands)
            .map(|mark| mark.exit)
    }
    pub(super) fn pointer_down(&mut self, at: Vec2, modifiers: Modifiers) {
        self.drag = None;
        let Some(hover) = self.hover_at(at) else {
            return;
        };
        let cell = hover.cell;
        let take_value = self.tool == Tool::Eyedropper || (self.tool.paints() && modifiers.alt);
        if take_value {
            if cell.is_inside() {
                self.paint_value = hover.value;
            }
            return;
        }
        match self.tool {
            Tool::Brush => {
                if let Some(map) = &mut self.map {
                    map.history.begin_group();
                }
                self.paint(&tools::brush_cells(cell, self.brush_size));
                self.drag = Some(Drag::Stroke { last: cell });
            }
            Tool::Rectangle => {
                self.drag = Some(Drag::Rectangle {
                    from: cell,
                    to: cell,
                });
            }
            Tool::Fill => {
                let Some(map) = &self.map else { return };
                let collision = &map.document.collision;
                let cells = tools::fill_cells(|cell| collision.value(cell), cell);
                self.paint(&cells);
            }
            Tool::Eyedropper => {}
            Tool::Select => {
                if modifiers.ctrl {
                    if let Some(exit) = self.exit_under(at) {
                        self.follow_exit(exit);
                    }
                    return;
                }
                if let Some(path) = self.handle_under(at) {
                    if let Some(map) = &mut self.map {
                        map.history.begin_group();
                    }
                    self.select_cue(path.clone());
                    self.timeline.dragging = Some(path);
                    self.drag = Some(Drag::Cue);
                    return;
                }
                let picked = self.pick(at);
                self.selection = picked.map(|(selection, _)| selection);
                self.drag = Some(match picked {
                    Some((selection, true)) => {
                        if let Some(map) = &mut self.map {
                            map.history.begin_group();
                        }
                        if modifiers.shift {
                            Drag::Turn(selection)
                        } else {
                            Drag::Move(selection)
                        }
                    }
                    _ => Drag::Pan { last: at },
                });
            }
        }
    }
    pub(super) fn pointer_move(&mut self, at: Vec2) {
        let Some(drag) = self.drag else { return };
        match drag {
            Drag::Pan { last } => {
                self.view.pan(at - last);
                self.drag = Some(Drag::Pan { last: at });
            }
            Drag::Stroke { last } => {
                let Some(hover) = self.hover_at(at) else {
                    return;
                };
                let cells: Vec<Cell> = tools::line_cells(last, hover.cell)
                    .into_iter()
                    .flat_map(|cell| tools::brush_cells(cell, self.brush_size))
                    .collect();
                self.paint(&cells);
                self.drag = Some(Drag::Stroke { last: hover.cell });
            }
            Drag::Rectangle { from, .. } => {
                if let Some(hover) = self.hover_at(at) {
                    self.drag = Some(Drag::Rectangle {
                        from,
                        to: hover.cell,
                    });
                }
            }
            Drag::Move(selection) => self.move_selection(selection, at),
            Drag::Turn(selection) => self.turn_selection(selection, at),
            Drag::Cue => {
                if let Some(path) = self.timeline.dragging.clone() {
                    self.set_cue_point(&path, at);
                }
            }
        }
    }
    pub(super) fn pointer_up(&mut self) {
        let drag = self.drag.take();
        self.timeline.dragging = None;
        if let Some(Drag::Rectangle { from, to }) = drag {
            self.paint(&tools::rectangle_cells(from, to));
        }
        if let Some(map) = &mut self.map {
            map.history.end_group();
        }
        if drag.is_some() || self.tool.paints() {
            self.refresh_story();
        }
    }
    /// The marker under a canvas point: a path point, an NPC or an exit's arrival (those whose
    /// layer is shown), which a drag moves; else the exit whose trigger cell is there.
    fn pick(&self, at: Vec2) -> Option<(Selection, bool)> {
        let map = self.map.as_ref()?;
        let near = |background: Vec2| self.view.to_canvas(background).distance(at) <= PICK_RADIUS;
        let marker = PICKED_LAYERS
            .into_iter()
            .filter(|layer| self.layers.shows(*layer))
            .find_map(|layer| marker_near(&map.overlay, layer, &near));
        match marker {
            Some(selection) => Some((selection, true)),
            None => self
                .exit_under(at)
                .map(|exit| (Selection::Exit(exit), false)),
        }
    }
    /// The original position of what a selection names.
    pub(super) fn position_of(&self, selection: Selection) -> Option<RawVec3> {
        let document = &self.map.as_ref()?.document;
        match selection {
            Selection::Exit(exit) => document.warp(exit).map(|warp| warp.spawn),
            Selection::Npc(slot) => document.npcs.get(slot).map(|npc| npc.position),
            Selection::Waypoint { slot, part } => document
                .npcs
                .get(slot)
                .and_then(|npc| npc.waypoints.get(part).copied()),
            Selection::Door(slot) => self.places().doors.get(slot).map(|door| door.position),
            Selection::Toilet(index) => self.places().toilet.map(|toilet| {
                let (x, z) = if index == 0 {
                    (toilet.x1, toilet.z1)
                } else {
                    (toilet.x2, toilet.z2)
                };
                RawVec3 { x, y: 0, z }
            }),
        }
    }
    /// The point of the ground under a canvas point at the height of an original position, in
    /// the original's axes.
    pub(crate) fn ground_under(&self, at: Vec2, height_of: RawVec3) -> Option<RawVec3> {
        let map = self.map.as_ref()?;
        let height = world::to_world(height_of.into()).y;
        let ground = map
            .camera
            .ground_at_background(self.view.to_background(at), height)?;
        let original = world::from_original_axes(ground);
        Some(RawVec3 {
            x: original.x.round() as i32,
            y: height_of.y,
            z: original.z.round() as i32,
        })
    }
}

/// The layers whose markers a drag picks, in the order they win.
const PICKED_LAYERS: [Layer; 5] = [
    Layer::Waypoints,
    Layer::Npcs,
    Layer::Doors,
    Layer::Toilet,
    Layer::Exits,
];

/// The marker of one layer that `near` accepts.
fn marker_near(
    overlay: &MapOverlay,
    layer: Layer,
    near: &impl Fn(Vec2) -> bool,
) -> Option<Selection> {
    match layer {
        Layer::Waypoints => overlay.npcs.iter().find_map(|npc| {
            let (_, &part) = npc
                .waypoints
                .iter()
                .zip(&npc.parts)
                .find(|(point, _)| near(**point))?;
            Some(Selection::Waypoint {
                slot: npc.slot,
                part,
            })
        }),
        Layer::Npcs => overlay
            .npcs
            .iter()
            .find(|npc| npc.position.is_some_and(|arrow| near(arrow.from)))
            .map(|npc| Selection::Npc(npc.slot)),
        Layer::Doors => overlay
            .doors
            .iter()
            .find(|door| near(door.position.from))
            .map(|door| Selection::Door(door.slot)),
        Layer::Toilet => overlay
            .toilet?
            .into_iter()
            .position(near)
            .map(Selection::Toilet),
        Layer::Exits => overlay
            .exits
            .iter()
            .filter(|exit| exit.is_used())
            .find(|exit| exit.arrival.is_some_and(|arrow| near(arrow.from)))
            .map(|exit| Selection::Exit(exit.exit)),
        _ => None,
    }
}
