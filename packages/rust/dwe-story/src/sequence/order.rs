//! How each story command plays on the timeline.

use super::moves::Pace;
use super::operands::{frames_of, yaw_of};
use super::*;

impl Walker<'_, '_> {
    pub(super) fn call(&mut self, call: &Expr, line: usize, path: &StmtPath) -> bool {
        if let Some(name) = call.routine_call_name() {
            return self.routine_call(name, path);
        }
        let Some((name, arguments)) = call.story_call_name() else {
            return true;
        };
        let order = Order {
            name,
            operands: arguments.iter().map(number).collect(),
            line,
            path,
            start: self.frame,
            routine: self.routine.clone(),
        };
        match name {
            "play_animation" => self.animate(&order),
            "entity_set_rotation" => self.turn(&order, order.arg(1).map(yaw_of)),
            "entity_look_at_entity" => {
                let yaw = order.arg(0).zip(order.arg(1));
                self.turn(
                    &order,
                    yaw.and_then(|(who, target)| self.facing(who, target)),
                );
            }
            "move_camera_to" | "move_camera_to_entity" => self.camera_order(&order),
            _ if WALKS.contains(&name.trim_end_matches("_with_camera")) => self.walk_order(&order),
            _ => return self.flow_order(&order),
        }
        true
    }

    /// Runs a routine of the file inline, under the statement that calls it.
    pub(super) fn routine_call(&mut self, name: &str, path: &StmtPath) -> bool {
        let Some(body) = (self.routines)(name) else {
            return true;
        };
        if self.depth >= MOST_ROUTINE_DEPTH {
            return true;
        }
        self.depth += 1;
        let outer = self.routine.replace(name.to_owned());
        let going = self.block(body, &StmtPath::default(), Some(path));
        self.routine = outer;
        self.depth -= 1;
        going
    }

    /// The orders that take time or end the section. False when the section ended.
    pub(super) fn flow_order(&mut self, order: &Order) -> bool {
        match order.name {
            "show_textbox" | "set_selection" => self.hold(order, Track::Text, TEXT_FRAMES),
            "set_dialog_owner" | "set_textbox_mode" | "set_textbox_size" | "set_textbox_origin" => {
                self.push(order.cue(Track::Text, 0, Hold::Runs));
            }
            "fadeout_hud" => {
                self.push(order.cue(Track::Text, 1, Hold::Frames));
                self.frame += 1;
            }
            "delay" => {
                let frames = order.arg(0).map_or(1, frames_of);
                self.push(order.cue(Track::Wait, frames, Hold::Frames));
                self.frame += frames;
            }
            "wait_for_entity" => self.wait_for(order),
            "play_sound" | "set_bgm" | "stop_bgm" => {
                self.push(order.cue(Track::Audio, 0, Hold::Runs))
            }
            "start_battle" | "call_routine" | "call_partner_routine" => {
                self.hold(order, Track::Story, SCENE_FRAMES);
            }
            "warp_to" | "teleport" | "jump_to_file" => {
                self.push(order.cue(Track::Story, MAP_CHANGE_FRAMES, Hold::Ends));
                self.sequence.ends = true;
                return false;
            }
            _ => self.push(order.cue(Track::Story, 0, Hold::Runs)),
        }
        true
    }

    /// An order that waits for the player an estimated count of frames.
    pub(super) fn hold(&mut self, order: &Order, track: Track, frames: u32) {
        let mut cue = order.cue(track, frames, Hold::Player);
        cue.estimated = true;
        self.push(cue);
        self.frame += frames;
    }

    /// `wait_for_entity`: waits until the slots it names are free.
    pub(super) fn wait_for(&mut self, order: &Order) {
        let until = match order.arg(0) {
            Some(WAIT_ALL) => self.busy.values().copied().max(),
            Some(WAIT_CAMERA) => self.busy.get(&Track::Camera).copied(),
            Some(id) => self.busy.get(&Track::Actor(id)).copied(),
            None => None,
        }
        .unwrap_or(self.frame)
        .max(self.frame);
        self.push(order.cue(Track::Wait, until - self.frame, Hold::Movement));
        self.frame = until;
    }

    pub(super) fn animate(&mut self, order: &Order) {
        let Some(who) = order.arg(0) else {
            self.push(order.cue(Track::Story, 0, Hold::Runs));
            return;
        };
        let mut animation = order.cue(Track::Actor(who), ANIMATION_FRAMES, Hold::Runs);
        animation.estimated = true;
        self.push(animation);
    }

    /// The walks and moves of a character: where to and at what pace.
    pub(super) fn walk_order(&mut self, order: &Order) {
        let arg = |index| order.arg(index);
        let ground = |x: Option<i64>, z: Option<i64>| x.zip(z).map(|(x, z)| ground_point(x, z));
        let (to, pace) = match order.name.trim_end_matches("_with_camera") {
            "entity_walk_to" => (
                ground(arg(1), arg(2)),
                Pace::Speed(self.walk_speed(arg(0), arg(3))),
            ),
            "entity_walk_to_entity" => {
                let to = arg(0)
                    .zip(arg(2))
                    .and_then(|(who, target)| self.near(who, target));
                (to, Pace::Speed(self.walk_speed(arg(0), arg(1))))
            }
            "entity_move_to" => (ground(arg(1), arg(2)), Pace::Frames(arg(3))),
            "entity_move_to_entity" => {
                let to = arg(1).and_then(|target| self.position(Track::Actor(target)));
                (to, Pace::Frames(arg(2)))
            }
            _ => (
                self.axis_point(arg(0), arg(1), arg(2)),
                Pace::Frames(arg(3)),
            ),
        };
        self.go(order, to, pace, order.name.ends_with("camera"));
    }

    /// Where `entity_move_to_axis` sends a character: its place with one axis changed.
    pub(super) fn axis_point(
        &self,
        who: Option<i64>,
        at: Option<i64>,
        axis: Option<i64>,
    ) -> Option<Vec3> {
        let (who, at, axis) = (who?, at?, axis?);
        let mut point = self.position(Track::Actor(who))?;
        match axis {
            0 => point.x = at as f32,
            1 => point.y = -(at as f32),
            _ => point.z = -(at as f32),
        }
        Some(point)
    }

    pub(super) fn camera_order(&mut self, order: &Order) {
        let (to, frames) = if order.name == "move_camera_to" {
            let to = order
                .arg(1)
                .zip(order.arg(2))
                .map(|(x, z)| ground_point(x, z));
            (to, order.arg(0))
        } else {
            let to = order
                .arg(0)
                .and_then(|who| self.position(Track::Actor(who)));
            (to, order.arg(1))
        };
        self.pan(order, to, frames);
    }
}

/// The walks and moves of a character, without their `_with_camera` ending.
pub(super) const WALKS: [&str; 5] = [
    "entity_walk_to",
    "entity_walk_to_entity",
    "entity_move_to",
    "entity_move_to_entity",
    "entity_move_to_axis",
];

/// A story command being run: its operands and where it is.
pub(super) struct Order<'p> {
    name: &'p str,
    operands: Vec<Option<i64>>,
    line: usize,
    path: &'p StmtPath,
    start: u32,
    routine: Option<String>,
}

impl Order<'_> {
    pub(super) fn arg(&self, index: usize) -> Option<i64> {
        self.operands.get(index).copied().flatten()
    }

    /// The command's cue on a track; estimated when an operand is not a number.
    pub(super) fn cue(&self, track: Track, frames: u32, hold: Hold) -> Cue {
        Cue {
            path: self.path.clone(),
            line: self.line,
            command: self.name.to_owned(),
            track,
            start: self.start,
            frames,
            hold,
            estimated: !self.operands.iter().all(Option::is_some),
            cut: false,
            routine: self.routine.clone(),
            way: None,
            facing: None,
        }
    }
}
