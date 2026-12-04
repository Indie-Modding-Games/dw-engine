//! Moving, turning and centring the selected marker.

use dwe_map::table::MapDoor;

use super::*;

impl Mapper {
    pub(super) fn move_selection(&mut self, selection: Selection, at: Vec2) {
        let Some((_, point)) = self.ground_for(selection, at) else {
            return;
        };
        match selection {
            Selection::Exit(exit) => self.edit_warp(exit, |warp| warp.spawn = point),
            Selection::Npc(slot) => self.edit_npc(slot, |npc| npc.position = point),
            Selection::Waypoint { slot, part } => {
                if self.npc(slot).is_some_and(|npc| part < npc.waypoints.len()) {
                    self.edit_npc(slot, |npc| npc.waypoints[part] = point);
                }
            }
            Selection::Door(slot) => self.edit_door(slot, |door| door.position = point),
            Selection::Toilet(index) => {
                if let Some(mut toilet) = self.places().toilet {
                    if index == 0 {
                        (toilet.x1, toilet.z1) = (point.x, point.z);
                    } else {
                        (toilet.x2, toilet.z2) = (point.x, point.z);
                    }
                    self.set_toilet(Some(toilet));
                }
            }
        }
    }
    /// Turns an exit's arrival or an NPC to face the ground under a canvas point.
    pub(super) fn turn_selection(&mut self, selection: Selection, at: Vec2) {
        let Some((position, point)) = self.ground_for(selection, at) else {
            return;
        };
        let direction = world::to_world(point.into()) - world::to_world(position.into());
        if direction.length_squared() < 1.0 {
            return;
        }
        let rotation = world::rotation_facing(direction);
        self.set_rotation(selection, |_| rotation);
    }
    pub(super) fn rotate(&mut self, angle: i32) {
        if let Some(selection) = self.selection {
            self.set_rotation(selection, |rotation| {
                (rotation + angle).rem_euclid(world::ORIGINAL_ANGLE_PER_TURN)
            });
        }
    }
    fn set_rotation(&mut self, selection: Selection, turn: impl Fn(i32) -> i32) {
        match selection {
            Selection::Exit(exit) => {
                self.edit_warp(exit, |warp| warp.rotation = turn(warp.rotation))
            }
            Selection::Npc(slot) => {
                self.edit_npc(slot, |npc| npc.rotation.y = turn(npc.rotation.y))
            }
            Selection::Door(slot) => {
                self.edit_door(slot, |door| door.rotation = turn(door.rotation))
            }
            Selection::Waypoint { .. } | Selection::Toilet(_) => {}
        }
    }
    /// Where the selected marker is, and the ground under a canvas point at its height.
    fn ground_for(&self, selection: Selection, at: Vec2) -> Option<(RawVec3, RawVec3)> {
        let position = self.position_of(selection)?;
        Some((position, self.ground_under(at, position)?))
    }
    fn npc(&self, slot: usize) -> Option<&Npc> {
        self.map.as_ref()?.document.npcs.get(slot)
    }
    fn edit_warp(&mut self, exit: i32, edit: impl FnOnce(&mut Warp)) {
        let warp = self.map.as_ref().and_then(|map| map.document.warp(exit));
        if let Some(mut warp) = warp.cloned() {
            edit(&mut warp);
            self.set_warp(warp);
        }
    }
    fn edit_npc(&mut self, slot: usize, edit: impl FnOnce(&mut Npc)) {
        if let Some(mut npc) = self.npc(slot).cloned() {
            edit(&mut npc);
            self.set_npc(slot, npc);
        }
    }
    fn edit_door(&mut self, slot: usize, edit: impl FnOnce(&mut MapDoor)) {
        if let Some(mut door) = self.places().doors.get(slot).cloned() {
            edit(&mut door);
            self.set_door(slot, door);
        }
    }
    /// Centres the view on the selection, at a readable zoom.
    pub(super) fn center_selection(&mut self) {
        let Some(selection) = self.selection else {
            return;
        };
        let Some(position) = self.position_of(selection) else {
            return;
        };
        let Some(map) = &self.map else { return };
        let world = world::to_world(position.into());
        if let Some(point) = map.camera.project_to_background(world) {
            self.view.center = point.pixel;
            self.view.zoom = self.view.zoom.max(1.0);
        }
    }
}
