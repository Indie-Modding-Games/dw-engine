//! The open section as a timeline over the map (apps/docs/modules/apps/mapper.md#sequences): the
//! model is [`dwe_story::sequence`]; this module places it on the map shown (where the player, the
//! partner and the NPCs stand when it starts), finds its markers on the canvas and turns the
//! timeline's gestures into section edits, which go through [`crate::StoryEdit`] like the section
//! editor's (one undo step each, saved as story patches).

use std::collections::BTreeMap;

use dwe_map::world;
use dwe_story::ast::{Block, Expr, Stmt, StmtKind};
use dwe_story::edit::{self, StmtPath};
use dwe_story::sequence::{
    self, PARTNER, PLAYER, Pose, Sequence, Stage, Track, frames_operand, point_operands,
};
use dwe_story::{Event, EventKind, StoryFile};
use glam::{Vec2, Vec3};

use crate::session::{Mapper, Message};
use crate::story::{StoryEdit, TestPlan};
use crate::text;

mod cues;
mod play;

/// How far behind the player the partner starts, in world units.
const PARTNER_BEHIND: f32 = 150.0;
/// A new wait's frames, a new pan's.
const NEW_FRAMES: i64 = 20;

/// What the timeline keeps.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Timeline {
    pub shown: bool,
    /// The frame the canvas shows, in frames of the original.
    pub playhead: f32,
    /// The statement whose marker is dragged on the canvas.
    pub dragging: Option<StmtPath>,
}

/// A marker of the timeline on the canvas that a drag moves: where a walk, a slide or a pan goes.
#[derive(Clone, Debug, PartialEq)]
pub struct Handle {
    pub path: StmtPath,
    pub track: Track,
    /// Where it goes, in background pixels.
    pub at: Vec2,
}

/// The code "play from here" sends, and the statement of the section each of its lines copies.
#[derive(Clone, Debug, PartialEq)]
pub struct SentSection {
    pub script: u16,
    pub section: u16,
    /// A story patch of the script with the section (the control channel's `story_run` code).
    pub code: String,
    pub lines: BTreeMap<usize, StmtPath>,
}

/// The commands the timeline adds.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NewCue {
    /// `entity_walk_to` to the point (or where the character stands).
    Walk,
    /// `entity_set_rotation` to face the point.
    Turn,
    Delay,
    /// `move_camera_to` the point (or where the camera is).
    CameraTo,
    /// `move_camera_to_entity` the character.
    CameraToEntity,
    Animation,
    /// `show_textbox` with a new line.
    Text,
}

impl NewCue {
    pub const ALL: [Self; 7] = [
        Self::Walk,
        Self::Turn,
        Self::Delay,
        Self::CameraTo,
        Self::CameraToEntity,
        Self::Animation,
        Self::Text,
    ];

    pub fn label(self) -> &'static str {
        match self {
            Self::Walk => text::cue_walk(),
            Self::Turn => text::cue_turn(),
            Self::Delay => text::cue_delay(),
            Self::CameraTo => text::cue_camera(),
            Self::CameraToEntity => text::cue_camera_entity(),
            Self::Animation => text::cue_animation(),
            Self::Text => text::cue_text(),
        }
    }
}

impl Mapper {
    /// Where everyone stands when the open section starts: the NPCs where the map puts them, the
    /// player at the event that runs the section (its cell, or in front of its NPC; else the
    /// arrival of the map's first exit), the partner behind, the camera on the player.
    pub fn stage(&self) -> Stage {
        let mut stage = Stage::default();
        let Some(map) = &self.map else { return stage };
        let document = &map.document;
        for npc in &document.npcs {
            stage.poses.insert(
                i64::from(npc.script_id),
                Pose {
                    position: world::to_world(npc.position.into()),
                    yaw: world::yaw_from_original(npc.rotation.y),
                },
            );
        }
        let open = self.section.as_ref();
        let event = open.and_then(|open| {
            self.events()
                .iter()
                .find(|event| event.script == open.script && event.section == open.section)
        });
        let player = event
            .and_then(|event| match event.kind {
                dwe_story::EventKind::Talk { slot } => document.npcs.get(slot).map(|npc| {
                    let at = world::to_world(npc.position.into());
                    let ahead = world::forward_of_yaw(world::yaw_from_original(npc.rotation.y));
                    let player = at + ahead * PARTNER_BEHIND;
                    Pose {
                        position: player,
                        yaw: (at - player).x.atan2((at - player).z),
                    }
                }),
                _ => event
                    .centre_cell()
                    .map(|cell| Pose::at(world::cell_center(cell))),
            })
            .or_else(|| {
                document
                    .warps
                    .iter()
                    .find(|warp| warp.target_map_id.is_some())
                    .map(|warp| Pose {
                        position: world::to_world(warp.spawn.into()),
                        yaw: world::yaw_from_original(warp.rotation),
                    })
            })
            .unwrap_or(Pose::at(Vec3::ZERO));
        let behind = player.position - world::forward_of_yaw(player.yaw) * PARTNER_BEHIND;
        stage.poses.insert(PLAYER, player);
        stage.poses.insert(
            PARTNER,
            Pose {
                position: behind,
                yaw: player.yaw,
            },
        );
        stage.camera = player.position;
        stage
    }

    /// The timeline of the code the section editor shows, following the `if` arms to the line
    /// chosen.
    pub fn sequence(&self) -> Option<Sequence> {
        let code = self.open_code()?;
        let file = self.open_file()?;
        let routines = routines_of(file);
        let follow = self.section.as_ref()?.selected.as_ref();
        Some(Sequence::derive(code, &routines, &self.stage(), follow))
    }

    /// The markers a drag moves: where the walks, slides and pans of the section's own code go.
    pub fn handles(&self, sequence: &Sequence) -> Vec<Handle> {
        let Some(map) = &self.map else {
            return Vec::new();
        };
        sequence
            .cues
            .iter()
            .filter(|cue| cue.routine.is_none() && point_operands(&cue.command).is_some())
            .filter_map(|cue| {
                let (_, to) = cue.way?;
                let at = map.camera.project_to_background(to)?.pixel;
                Some(Handle {
                    path: cue.path.clone(),
                    track: cue.track,
                    at,
                })
            })
            .collect()
    }

    /// The marker under a canvas point: the chosen statement's, else a character's before the
    /// camera's (a pan often goes where a walk does), the latest first.
    pub(crate) fn handle_under(&self, at: Vec2) -> Option<StmtPath> {
        if !self.timeline.shown {
            return None;
        }
        let sequence = self.sequence()?;
        let mut under: Vec<Handle> = self
            .handles(&sequence)
            .into_iter()
            .filter(|handle| {
                self.view.to_canvas(handle.at).distance(at) <= crate::session::PICK_RADIUS
            })
            .collect();
        let selected = self
            .section
            .as_ref()
            .and_then(|open| open.selected.as_ref());
        under.reverse();
        under.sort_by_key(|handle| {
            (
                selected != Some(&handle.path),
                handle.track == Track::Camera,
            )
        });
        under.into_iter().next().map(|handle| handle.path)
    }
}

/// The routines of a story file, by name.
pub fn routines_of<'f>(file: &'f StoryFile) -> impl Fn(&str) -> Option<&'f Block> + 'f {
    move |name: &str| file.routine(name).map(|routine| &routine.body)
}
