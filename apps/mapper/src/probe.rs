//! "Test event": runs an event of the map shown in the connected game. The editor works out
//! the story writes that get past the section's early ends (`Mapper::test_plan`), asks first,
//! then reads the story, writes, reloads the map, puts the player where the event runs and
//! presses confirm when it needs it; a moment later it reads the story again and keeps what
//! changed for the story panel. Nothing waits: each frame looks at what the link said.
//!
//! The timeline's "Play" and "Play from here" do the same first steps, then start
//! the section with `story_run` (with the code sent for it, for the second) instead of pressing.

use std::time::{Duration, Instant};

use dwe_story::Event;
use dwe_story::needs::Need;
use eframe::egui;
use mapper_core::{Mapper, Message, TestPlan, text};
use mapper_live::{Command, StoryRun, StoryWrite};

use crate::app::MapperApp;

mod diff;
mod steps;
mod window;

pub use diff::{StoryDiff, diff_lines};
pub use steps::tick;
pub use window::show;
use window::story_write;

/// How long the event runs before the story is read again.
const RUN_FOR: Duration = Duration::from_millis(1500);
/// How long a story read may take before the test gives up on it.
const READ_WAIT: Duration = Duration::from_secs(5);
/// How long the game may take to load the map again (a debug build takes seconds).
const RELOAD_WAIT: Duration = Duration::from_secs(60);
/// How long after the reload confirm is pressed, at the soonest: the map's entry section runs
/// first (it spawns the NPCs), and the press waits for it to end.
const PRESS_AFTER: Duration = Duration::from_millis(600);
/// How long the press waits for a story script to end before it goes anyway.
const BUSY_WAIT: Duration = Duration::from_secs(10);
/// The confirm press: the key and how many ticks it is held.
const PRESS_KEY: &str = "space";
const PRESS_TICKS: u64 = 6;

/// The test of an event, step by step.
#[derive(Clone, Debug, Default)]
enum Stage {
    #[default]
    Idle,
    /// The question, with what the test will do.
    Asking { plan: TestPlan },
    /// Waiting for the story as it is before the test.
    ReadingBefore {
        plan: TestPlan,
        reads: u64,
        since: Instant,
    },
    /// The story is written and the map loads again; then the player goes to the event.
    Reloading {
        before: Snapshot,
        plan: TestPlan,
        reloads: u64,
        failures: u64,
        since: Instant,
    },
    /// The player is at the event; confirm is pressed from `at`, once no script runs.
    Pressing { before: Snapshot, at: Instant },
    /// The map is in again; the section is started from `at`, once no script runs.
    Starting { run: StoryRun, at: Instant },
    /// The event runs.
    Running { before: Snapshot, until: Instant },
    /// Waiting for the story after the test.
    ReadingAfter {
        before: Snapshot,
        reads: u64,
        since: Instant,
    },
}

/// The story's triggers on and its variables not 0.
#[derive(Clone, Debug, Default, PartialEq)]
struct Snapshot {
    triggers: Vec<u32>,
    variables: Vec<(u32, i64)>,
}

/// The test of an event and the last one's result.
#[derive(Debug, Default)]
pub struct Probe {
    stage: Stage,
    /// The event of the test running or asked about, said.
    event: String,
    pub diff: Option<StoryDiff>,
    /// What the test starts with `story_run` instead of pressing (the timeline's play).
    run: Option<StoryRun>,
}

impl Probe {
    /// Whether a test is running.
    pub fn is_running(&self) -> bool {
        !matches!(self.stage, Stage::Idle | Stage::Asking { .. })
    }
}

/// Asks before testing an event of the map shown.
pub fn ask(app: &mut MapperApp, event: &Event) {
    let plan = app.mapper.test_plan(event);
    app.probe.run = None;
    app.probe.event = format!(
        "{} · {}",
        text::event_kind(event.kind),
        text::section_name(event.script, event.section)
    );
    app.probe.stage = Stage::Asking { plan };
}

/// Asks before playing the open section in the game, with `story_run` doing the start.
pub fn ask_play(app: &mut MapperApp, run: StoryRun) {
    let Some(plan) = app.mapper.play_plan() else {
        return;
    };
    app.probe.event = format!(
        "{} · {}",
        if run.code.is_some() {
            text::play_from_here()
        } else {
            text::play()
        },
        text::section_name(run.script, run.section)
    );
    app.probe.run = Some(run);
    app.probe.stage = Stage::Asking { plan };
}

/// The first step: read the story as it is.
fn start(app: &mut MapperApp) {
    let Stage::Asking { plan, .. } = std::mem::take(&mut app.probe.stage) else {
        return;
    };
    // The game refuses story writes while a script runs.
    if app.live.view.as_ref().is_some_and(|view| view.busy) {
        app.mapper
            .messages
            .push(Message::Error(text::test_busy().to_owned()));
        return;
    }
    app.live.send(Command::ReadStory);
    app.probe.stage = Stage::ReadingBefore {
        plan,
        reads: app.live.story_reads,
        since: Instant::now(),
    };
    app.mapper
        .messages
        .push(Message::Info(text::test_running().to_owned()));
}

fn snapshot(app: &MapperApp) -> Snapshot {
    app.live
        .story
        .as_ref()
        .map_or_else(Snapshot::default, |story| Snapshot {
            triggers: story.triggers.clone(),
            variables: story.variables.clone(),
        })
}
