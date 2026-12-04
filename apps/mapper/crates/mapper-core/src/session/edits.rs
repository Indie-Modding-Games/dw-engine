//! The map's edits and their undo steps: painting cells, warps, NPCs and their paths.

use super::*;

impl Mapper {
    /// Applies an edit to the map shown and records it; false when it changed nothing.
    pub(crate) fn record(&mut self, edit: Edit) -> bool {
        let Some(map) = &mut self.map else {
            return false;
        };
        // A brush stroke builds the events again when it ends.
        let story = !matches!(edit, Edit::Cells(_));
        let recorded = map.history.record(&mut map.document, &mut map.drafts, edit);
        if recorded {
            self.refresh_overlay();
            if story {
                self.refresh_story();
            }
        }
        recorded
    }
    pub(super) fn step_history(&mut self, undo: bool) {
        self.drag = None;
        let Some(map) = &mut self.map else { return };
        let stepped = if undo {
            map.history.undo(&mut map.document, &mut map.drafts)
        } else {
            map.history.redo(&mut map.document, &mut map.drafts)
        };
        if stepped {
            self.refresh_overlay();
            self.refresh_story();
        }
    }
    /// Paints the paint value on cells.
    pub(super) fn paint(&mut self, cells: &[Cell]) {
        let Some(map) = &self.map else { return };
        let value = self.paint_value;
        let changes = cells
            .iter()
            .filter(|cell| cell.is_inside())
            .map(|&cell| CellChange {
                cell,
                before: map.document.collision.value(cell),
                after: value,
            })
            .collect();
        self.record(Edit::Cells(changes));
    }
    pub(super) fn set_warp(&mut self, warp: Warp) {
        let Some(before) = self
            .map
            .as_ref()
            .and_then(|map| map.document.warp(warp.exit).cloned())
        else {
            return;
        };
        self.record(Edit::Warp {
            before,
            after: warp,
        });
    }
    pub(super) fn set_npc(&mut self, slot: usize, npc: Npc) {
        let Some(before) = self
            .map
            .as_ref()
            .and_then(|map| map.document.npcs.get(slot).cloned())
        else {
            return;
        };
        self.record(Edit::Npc {
            slot,
            before: Box::new(before),
            after: Box::new(npc),
        });
    }
    /// Changes an NPC's path; false when the change does not apply.
    fn edit_path(&mut self, slot: usize, change: impl Fn(&Npc) -> Option<Npc>) -> bool {
        let Some(npc) = self
            .map
            .as_ref()
            .and_then(|map| map.document.npcs.get(slot))
            .and_then(change)
        else {
            return false;
        };
        self.set_npc(slot, npc);
        true
    }
    pub(super) fn add_waypoint(&mut self, slot: usize, at: Option<Vec2>) {
        let Some(npc) = self
            .map
            .as_ref()
            .and_then(|map| map.document.npcs.get(slot))
        else {
            return;
        };
        let point = at
            .and_then(|at| self.ground_under(at, npc.position))
            .unwrap_or(RawVec3 {
                x: npc.position.x + NEW_POINT_OFFSET,
                ..npc.position
            });
        let part = tools::path_length(npc);
        if self.edit_path(slot, |npc| tools::add_part(npc, point)) {
            self.selection = Some(Selection::Waypoint { slot, part });
        }
    }

    pub(super) fn set_variant(&mut self, variant: String) {
        if variant != self.variant {
            self.variant = variant;
            self.revision += 1;
        }
    }

    pub(super) fn set_tool(&mut self, tool: Tool) {
        self.tool = tool;
        self.drag = None;
    }

    /// Opens (or closes) one undo step around the edits that follow.
    pub(super) fn group_edits(&mut self, begin: bool) {
        if let Some(map) = &mut self.map {
            if begin {
                map.history.begin_group();
            } else {
                map.history.end_group();
            }
        }
    }

    pub(super) fn paint_rect(&mut self, from: Cell, to: Cell, value: u8) {
        let cells: Vec<Cell> = (from.row.min(to.row)..=from.row.max(to.row))
            .flat_map(|row| {
                (from.column.min(to.column)..=from.column.max(to.column))
                    .map(move |column| Cell::new(column, row))
            })
            .collect();
        let paint = std::mem::replace(&mut self.paint_value, value);
        self.paint(&cells);
        self.paint_value = paint;
        self.group_edits(false);
        self.refresh_story();
    }

    pub(super) fn remove_waypoint(&mut self, slot: usize, part: usize) {
        self.edit_path(slot, |npc| tools::remove_part(npc, part));
        self.selection = Some(Selection::Npc(slot));
    }

    pub(super) fn move_waypoint(&mut self, slot: usize, part: usize, later: bool) {
        if self.edit_path(slot, |npc| tools::move_part(npc, part, later)) {
            let part = if later {
                part + 1
            } else {
                part.saturating_sub(1)
            };
            self.selection = Some(Selection::Waypoint { slot, part });
        }
    }

    pub(super) fn delete_selection(&mut self) {
        if let Some(Selection::Waypoint { slot, part }) = self.selection {
            self.remove_waypoint(slot, part);
        }
    }
}
