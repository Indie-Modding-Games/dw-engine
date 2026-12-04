//! The move slots: turns, walks, slides and the camera's pans, and the cut of a move another order replaces.

use super::operands::{frames_of, lerp_angle};
use super::order::Order;
use super::*;

impl Walker<'_, '_> {
    /// Fills a slot: a move there still going ends now where it got to.
    fn take_slot(&mut self, track: Track) {
        if let Some(&end) = self.busy.get(&track)
            && end > self.frame
            && let Some((cue, segment)) = self.moving.remove(&track)
        {
            let frame = self.frame as f32;
            let stopped = self.sequence.pose_at(track, frame);
            if let Some(index) = segment {
                let part = &mut self.sequence.segments[index];
                part.frames = self.frame - part.start;
                if let Some(pose) = stopped {
                    part.to = pose;
                }
            }
            let cut = &mut self.sequence.cues[cue];
            cut.frames = self.frame - cut.start;
            cut.cut = true;
            if let (Some(pose), Some((from, _))) = (stopped, cut.way) {
                cut.way = Some((from, pose.position));
            }
            if let Some(pose) = stopped {
                self.poses.insert(track, pose);
            }
        }
    }

    /// Records a move of a slot from its pose to `to` over `frames`.
    pub(super) fn moves(&mut self, track: Track, mut cue: Cue, to: Pose, frames: u32) {
        self.take_slot(track);
        let from = self.poses.get(&track).copied().unwrap_or(to);
        cue.frames = frames;
        let segment = self.sequence.segments.len();
        self.sequence.segments.push(Segment {
            track,
            start: self.frame,
            frames,
            from,
            to,
        });
        self.moving
            .insert(track, (self.sequence.cues.len(), Some(segment)));
        self.push(cue);
        self.busy.insert(track, self.frame + frames);
        self.poses.insert(track, to);
    }

    /// The actor the order moves, its slot taken; an order without one runs on the story track.
    fn actor_track(&mut self, order: &Order) -> Option<(i64, Track)> {
        let Some(who) = order.arg(0) else {
            self.push(order.cue(Track::Story, 0, Hold::Runs));
            return None;
        };
        let track = Track::Actor(who);
        self.take_slot(track);
        Some((who, track))
    }

    /// A one-frame cue for a move whose target is not known.
    fn push_unknown(&mut self, order: &Order, track: Track) {
        let mut unknown = order.cue(track, 1, Hold::Runs);
        unknown.estimated = true;
        self.push(unknown);
    }

    pub(super) fn turn(&mut self, order: &Order, yaw: Option<f32>) {
        let Some((_, track)) = self.actor_track(order) else {
            return;
        };
        let Some(yaw) = yaw else {
            self.push_unknown(order, track);
            return;
        };
        let from = self.poses.get(&track).copied();
        let turned = from.map_or(0.0, |pose| lerp_angle(pose.yaw, yaw, 1.0) - pose.yaw);
        let frames = ((turned.abs() / LOOK_TURN_PER_FRAME).ceil() as u32).max(1);
        let mut turn = order.cue(track, frames, Hold::Runs);
        turn.facing = Some(yaw);
        let to = Pose {
            position: from.map_or(Vec3::ZERO, |pose| pose.position),
            yaw,
        };
        if from.is_none() {
            self.poses.insert(track, to);
        }
        self.moves(track, turn, to, frames);
    }

    pub(super) fn go(&mut self, order: &Order, to: Option<Vec3>, pace: Pace, camera: bool) {
        let Some((who, track)) = self.actor_track(order) else {
            return;
        };
        let from = self.position(track);
        let (Some(from), Some(to)) = (from, to) else {
            self.push_unknown(order, track);
            return;
        };
        let to = Vec3::new(to.x, from.y, to.z);
        let distance = (to - from).length();
        let (frames, estimated) = match pace {
            Pace::Speed(Some(speed)) if speed > 0.0 => (
                (distance / speed).ceil().max(1.0) as u32,
                who != PLAYER && who != PARTNER,
            ),
            Pace::Speed(_) => (1, true),
            Pace::Frames(Some(frames)) => (frames_of(frames), false),
            Pace::Frames(None) => (1, true),
        };
        let mut moved = order.cue(track, frames, Hold::Runs);
        moved.estimated |= estimated;
        moved.way = Some((from, to));
        let yaw = if distance > 1.0 {
            let direction = to - from;
            direction.x.atan2(direction.z)
        } else {
            self.poses.get(&track).map_or(0.0, |pose| pose.yaw)
        };
        moved.facing = Some(yaw);
        // A walker faces where it goes at once (as the walk tick turns it).
        if let Some(pose) = self.poses.get_mut(&track) {
            pose.yaw = yaw;
        }
        self.moves(track, moved, Pose { position: to, yaw }, frames);
        if camera && let Some(focus) = self.position(Track::Camera) {
            // The camera moves by the mover's steps (as the walk tick drags it).
            let shifted = Pose::at(focus + (to - from));
            self.take_slot(Track::Camera);
            let segment = Segment {
                track: Track::Camera,
                start: self.frame,
                frames,
                from: Pose::at(focus),
                to: shifted,
            };
            self.sequence.segments.push(segment);
            self.poses.insert(Track::Camera, shifted);
        }
    }

    pub(super) fn pan(&mut self, order: &Order, to: Option<Vec3>, frames: Option<i64>) {
        let mut pan = order.cue(Track::Camera, 1, Hold::Runs);
        self.take_slot(Track::Camera);
        let (Some(to), Some(from)) = (to, self.position(Track::Camera)) else {
            pan.estimated = true;
            self.push(pan);
            return;
        };
        let frames = frames.map_or(1, frames_of);
        pan.way = Some((from, to));
        self.moves(Track::Camera, pan, Pose::at(to), frames);
    }
}

/// How long a move takes: at a speed (units a frame) or in a count of frames.
#[derive(Clone, Copy)]
pub(super) enum Pace {
    Speed(Option<f32>),
    Frames(Option<i64>),
}
