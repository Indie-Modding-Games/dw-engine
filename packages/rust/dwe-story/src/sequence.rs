//! A section as a timeline (apps/docs/modules/apps/mapper.md#sequences): what each command of the
//! section does over time, on a track per character, one for the camera, the texts, the sound,
//! the waits and the rest of the story, so a scene can be seen and edited as it plays.
//!
//! The model runs the section like the interpreter (apps/docs/architecture/story-interpreter.md
//! §Corrutinas, fotogramas y esperas), in frames of the original (20 a second): commands run one
//! after the other in the same frame until one waits. Moves (walks, slides, turns, the camera's
//! pans) do not wait: they fill the move slot of their character, or the camera's, and the section
//! goes on; `wait_for_entity` waits for slots to empty, `delay` for its frames, a text box for the
//! player. A move ordered on a busy slot replaces the one there.
//!
//! What it cannot know it estimates, and says so: a walk's length comes from its distance and the
//! walk or run speed of the character (the player's and the partner's from the original, an
//! NPC's as the player's), an animation lasts [`ANIMATION_FRAMES`], a text box the player pages
//! [`TEXT_FRAMES`]. An `if` follows one arm: the one with the statement asked for, else the one
//! with the most commands (falling through a guard that only ends the section). A loop runs its
//! body once; a routine of the file runs inline, its commands under the statement that calls it.

use std::collections::BTreeMap;
use std::f32::consts::{PI, TAU};

use dwe_map::world::{forward_of_yaw, from_original_axes, rotation_facing, yaw_from_original};
use glam::Vec3;

use crate::ast::{Block, Expr, Stmt, StmtKind, walk_exprs};
use crate::edit::{StmtPath, children};

mod moves;
mod operands;
mod order;
mod play;
mod walk;

use operands::lerp_angle;

pub use operands::{
    frames_operand, ground_point, number, original_point, point_operands, rotation_of, sets_state,
};
pub use play::play_from;

/// Frames of the original a second.
pub const FRAMES_PER_SECOND: u32 = 20;
/// The script ids of the player and the partner (`story.PLAYER`, `story.PARTNER`).
pub const PLAYER: i64 = 0xFD;
pub const PARTNER: i64 = 0xFC;
/// How long the model gives a text box or a choice the player pages through: an estimate.
pub const TEXT_FRAMES: u32 = 40;
/// How long the model shows an animation it does not know the length of.
pub const ANIMATION_FRAMES: u32 = 20;
/// The fade out of a map change (map.c: scriptTickChangeMap), after which the section is over.
pub const MAP_CHANGE_FRAMES: u32 = 20;
/// The frames a battle or an engine routine (a menu, a scene) is shown with: an estimate.
pub const SCENE_FRAMES: u32 = 20;
/// `wait_for_entity`'s ids that are not characters (script_interp.c:1332-1393).
const WAIT_ALL: i64 = 0xFF;
const WAIT_CAMERA: i64 = 0xC8;
/// `entity_look_at_entity` turns 0x200 of 4096 a frame (overworld.c: rotateEntity).
const LOOK_TURN_PER_FRAME: f32 = TAU / 8.0;
/// How far short of a character a walk to it stops: a cell, an estimate of the touch test.
const TOUCH_DISTANCE: f32 = 100.0;
/// How deep routine calls are followed.
const MOST_ROUTINE_DEPTH: usize = 8;

/// How fast characters walk and run under a script, in world units a frame (100 a cell): the
/// root motion of their walk and run clips (packages/content/packs/game/field/rules.yaml).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Speeds {
    pub player: [f32; 2],
    pub partner: [f32; 2],
    /// An NPC's: its model's clips, which the editor does not read; the player's, estimated.
    pub other: [f32; 2],
}

impl Default for Speeds {
    fn default() -> Self {
        Self {
            player: [20.0, 50.0],
            partner: [22.6, 43.5],
            other: [20.0, 50.0],
        }
    }
}

/// A row of the timeline.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum Track {
    /// A character by its script id: the player, the partner or an NPC.
    Actor(i64),
    Camera,
    /// Text boxes, choices and who speaks.
    Text,
    Audio,
    /// Delays and waits for characters.
    Wait,
    /// Triggers, variables, items, map changes and every other command.
    Story,
}

/// How the section goes on after a command.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Hold {
    /// At once: a move or an instant change.
    Runs,
    /// After its frames.
    Frames,
    /// When the player pages the text or chooses.
    Player,
    /// When the slots it waits for are empty.
    Movement,
    /// Never: the section is over (a map change or a jump to another script).
    Ends,
}

/// Where a character stands and faces (world space, yaw in radians), or the camera's focus.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Pose {
    pub position: Vec3,
    pub yaw: f32,
}

impl Pose {
    pub fn at(position: Vec3) -> Self {
        Self { position, yaw: 0.0 }
    }
}

/// One command on the timeline.
#[derive(Clone, Debug, PartialEq)]
pub struct Cue {
    /// The statement of the section (a routine's commands are under the call that runs them).
    pub path: StmtPath,
    /// The line of the statement in the code it was read from (0 when edited, not read).
    pub line: usize,
    /// The story command (`entity_walk_to`...).
    pub command: String,
    pub track: Track,
    /// When it starts and how long it lasts, in frames.
    pub start: u32,
    pub frames: u32,
    pub hold: Hold,
    /// The length is a guess (see the module's notes), or an operand is not a number.
    pub estimated: bool,
    /// A later order on the same slot took over before it ended.
    pub cut: bool,
    /// The routine of the file it comes from.
    pub routine: Option<String>,
    /// A move's way, from and to (world space), for the canvas.
    pub way: Option<(Vec3, Vec3)>,
    /// The facing a turn ends with.
    pub facing: Option<f32>,
}

impl Cue {
    pub fn end(&self) -> u32 {
        self.start + self.frames
    }
}

/// A stretch of a character's (or the camera's) move between two poses.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Segment {
    pub track: Track,
    pub start: u32,
    pub frames: u32,
    pub from: Pose,
    pub to: Pose,
}

/// Where everyone stands when the section starts.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Stage {
    /// By script id: the player, the partner, the map's NPCs.
    pub poses: BTreeMap<i64, Pose>,
    /// The camera's focus.
    pub camera: Vec3,
    pub speeds: Speeds,
}

/// A section's timeline.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Sequence {
    pub cues: Vec<Cue>,
    pub segments: Vec<Segment>,
    /// The poses at frame 0 (the camera's under [`Track::Camera`]).
    pub start: BTreeMap<Track, Pose>,
    /// The last frame anything happens on.
    pub length: u32,
    /// Whether the section ends with a map change or a jump.
    pub ends: bool,
}

/// The routines a section's code may call, by name.
pub type Routines<'b> = dyn Fn(&str) -> Option<&'b Block> + 'b;

impl Sequence {
    /// The timeline of a section's code. `follow` picks the arms of the `if`s on the way to that
    /// statement.
    pub fn derive<'b>(
        body: &Block,
        routines: &Routines<'b>,
        stage: &Stage,
        follow: Option<&StmtPath>,
    ) -> Self {
        let mut walker = Walker {
            routines,
            speeds: stage.speeds,
            follow,
            frame: 0,
            poses: stage
                .poses
                .iter()
                .map(|(&id, &pose)| (Track::Actor(id), pose))
                .chain([(Track::Camera, Pose::at(stage.camera))])
                .collect(),
            busy: BTreeMap::new(),
            moving: BTreeMap::new(),
            sequence: Sequence::default(),
            depth: 0,
            routine: None,
        };
        walker.sequence.start = walker.poses.clone();
        walker.block(body, &StmtPath::default(), None);
        let mut sequence = walker.sequence;
        sequence.length = sequence
            .cues
            .iter()
            .map(Cue::end)
            .chain(sequence.segments.iter().map(|s| s.start + s.frames))
            .max()
            .unwrap_or(0);
        sequence
    }

    /// The rows the timeline shows: the player, the partner and the NPCs that do something, then
    /// the camera, the text, the sound, the waits and the rest, each once.
    pub fn tracks(&self) -> Vec<Track> {
        let mut tracks: Vec<Track> = self.cues.iter().map(|cue| cue.track).collect();
        tracks.sort_by_key(|track| match track {
            Track::Actor(PLAYER) => (0, 0),
            Track::Actor(PARTNER) => (1, 0),
            Track::Actor(id) => (2, *id),
            Track::Camera => (3, 0),
            Track::Text => (4, 0),
            Track::Audio => (5, 0),
            Track::Wait => (6, 0),
            Track::Story => (7, 0),
        });
        tracks.dedup();
        tracks
    }

    /// Where a character (or the camera) is at a frame, with the moves before it played.
    pub fn pose_at(&self, track: Track, frame: f32) -> Option<Pose> {
        let mut pose = *self.start.get(&track)?;
        for segment in self.segments.iter().filter(|s| s.track == track) {
            let start = segment.start as f32;
            if start > frame {
                break;
            }
            let span = segment.frames.max(1) as f32;
            let done = ((frame - start) / span).clamp(0.0, 1.0);
            pose = Pose {
                position: segment.from.position.lerp(segment.to.position, done),
                yaw: lerp_angle(segment.from.yaw, segment.to.yaw, done),
            };
        }
        Some(pose)
    }

    /// Every character with a pose (the camera left out).
    pub fn actors(&self) -> impl Iterator<Item = i64> + '_ {
        self.start.keys().filter_map(|track| match track {
            Track::Actor(id) => Some(*id),
            _ => None,
        })
    }

    /// The first cue of a statement.
    pub fn cue_of(&self, path: &StmtPath) -> Option<&Cue> {
        self.cues.iter().find(|cue| &cue.path == path)
    }

    /// The statement that runs at a frame: the last one started at or before it.
    pub fn path_at(&self, frame: u32) -> Option<&StmtPath> {
        self.cues
            .iter()
            .rfind(|cue| cue.start <= frame)
            .map(|cue| &cue.path)
    }

    /// The cue a running section stands at, from the lines its functions are at (innermost
    /// first, as `story_state` gives them): the first line a cue was read from.
    pub fn cue_at_lines(&self, lines: &[i64]) -> Option<&Cue> {
        lines.iter().find_map(|&line| {
            self.cues
                .iter()
                .rfind(|cue| cue.line != 0 && cue.line as i64 == line)
        })
    }
}

struct Walker<'r, 'a> {
    routines: &'r Routines<'a>,
    speeds: Speeds,
    follow: Option<&'r StmtPath>,
    frame: u32,
    poses: BTreeMap<Track, Pose>,
    /// When each slot's move ends.
    busy: BTreeMap<Track, u32>,
    /// The segment each slot moves on, to cut when another order takes the slot.
    moving: BTreeMap<Track, (usize, Option<usize>)>,
    sequence: Sequence,
    depth: usize,
    routine: Option<String>,
}
