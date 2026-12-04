//! Moving, turning and centring the selected marker.

use super::*;

impl Mapper {
    pub(super) fn move_selection(&mut self, selection: Selection, at: Vec2) {
        let Some(position) = self.position_of(selection) else {
            return;
        };
        let Some(point) = self.ground_under(at, position) else {
            return;
        };
        let Some(map) = &self.map else { return };
        match selection {
            Selection::Exit(exit) => {
                if let Some(warp) = map.document.warp(exit) {
                    let mut warp = warp.clone();
                    warp.spawn = point;
                    self.set_warp(warp);
                }
            }
            Selection::Npc(slot) => {
                if let Some(npc) = map.document.npcs.get(slot) {
                    let mut npc = npc.clone();
                    npc.position = point;
                    self.set_npc(slot, npc);
                }
            }
            Selection::Waypoint { slot, part } => {
                if let Some(npc) = map.document.npcs.get(slot) {
                    let mut npc = npc.clone();
                    if let Some(waypoint) = npc.waypoints.get_mut(part) {
                        *waypoint = point;
                        self.set_npc(slot, npc);
                    }
                }
            }
            Selection::Door(slot) => {
                if let Some(door) = self.places().doors.get(slot) {
                    let mut door = door.clone();
                    door.position = point;
                    self.set_door(slot, door);
                }
            }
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
        let Some(position) = self.position_of(selection) else {
            return;
        };
        let Some(point) = self.ground_under(at, position) else {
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
        let Some(map) = &self.map else { return };
        match selection {
            Selection::Exit(exit) => {
                if let Some(warp) = map.document.warp(exit) {
                    let mut warp = warp.clone();
                    warp.rotation = turn(warp.rotation);
                    self.set_warp(warp);
                }
            }
            Selection::Npc(slot) => {
                if let Some(npc) = map.document.npcs.get(slot) {
                    let mut npc = npc.clone();
                    npc.rotation.y = turn(npc.rotation.y);
                    self.set_npc(slot, npc);
                }
            }
            Selection::Door(slot) => {
                if let Some(door) = self.places().doors.get(slot) {
                    let mut door = door.clone();
                    door.rotation = turn(door.rotation);
                    self.set_door(slot, door);
                }
            }
            Selection::Waypoint { .. } | Selection::Toilet(_) => {}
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
