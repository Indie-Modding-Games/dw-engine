//! A client on its own thread, for an interface that must never wait on the game: it asks `live`
//! at a steady pace, reads the new warnings and errors of the game's log when `live` says there
//! are some, reads the story now and then when asked to, runs the interface's commands in the order
//! sent, and connects again when the game goes away (a game restarted on the same endpoint is
//! found again). What it learns comes back as [`Event`]s.

use std::sync::mpsc::{self, Receiver, RecvTimeoutError, Sender};
use std::thread::JoinHandle;
use std::time::{Duration, Instant};

use crate::answers::{
    GameStatus, LiveView, LogEntry, PreviewApplied, ReloadedMap, StoryRun, StoryState, StoryWrite,
};
use crate::{Endpoint, Error, LiveClient};

mod worker;

/// How often the link asks `live`: about 7 times a second, enough to follow a walk.
pub const LINK_POLL: Duration = Duration::from_millis(150);
/// How long the link waits before connecting again.
const RECONNECT: Duration = Duration::from_secs(1);
/// How often the story is read when it is followed.
const STORY_EVERY: Duration = Duration::from_secs(1);
/// How long closing the link waits for its thread to drop the preview and end.
const CLOSE_WAIT: Duration = Duration::from_secs(2);

/// What the interface asks the game, in order.
#[derive(Clone, Debug, PartialEq)]
pub enum Command {
    /// `status`, for what `live` leaves out (whether the debug overlay is on).
    Status,
    /// `reload_map` where the player stands.
    Reload,
    Overlay(Option<bool>),
    /// `preview_map`; a later preview or clear sent before this one ran replaces it.
    Preview {
        map: String,
        patch: String,
        pack: Option<String>,
    },
    ClearPreview,
    /// `place` with its text.
    Place(String),
    Pause,
    Resume,
    Advance(u64),
    /// `press`: keys held for some ticks.
    Press {
        keys: Vec<String>,
        ticks: u64,
    },
    StorySet(StoryWrite),
    /// `story_run`: a section, or code sent for it.
    StoryRun(StoryRun),
    /// Reads the story once now.
    ReadStory,
    /// Reads the story every second, or stops.
    FollowStory(bool),
}

impl Command {
    /// The channel's command it sends.
    pub fn name(&self) -> &'static str {
        match self {
            Self::Status => "status",
            Self::Reload => "reload_map",
            Self::Overlay(_) => "overlay",
            Self::Preview { .. } => "preview_map",
            Self::ClearPreview => "preview_clear",
            Self::Place(_) => "place",
            Self::Pause => "pause",
            Self::Resume => "resume",
            Self::Advance(_) => "advance",
            Self::Press { .. } => "press",
            Self::StorySet(_) => "story_set",
            Self::StoryRun(_) => "story_run",
            Self::ReadStory | Self::FollowStory(_) => "story_state",
        }
    }
}

/// A command the game did.
#[derive(Clone, Debug, PartialEq)]
pub enum Done {
    Status(GameStatus),
    Reloaded(ReloadedMap),
    Overlay(bool),
    Previewed {
        map: String,
        applied: PreviewApplied,
    },
    /// Whether there was a preview to drop.
    PreviewCleared(bool),
    Placed,
    /// Whether the game is paused now.
    Paused(bool),
    Advanced(u64),
    Pressed,
    StoryWritten(StoryWrite),
    /// The section started; whether it runs code that was sent.
    StoryRan {
        script: u16,
        section: u16,
        sent: bool,
    },
}

#[derive(Clone, Debug, PartialEq)]
pub enum Event {
    Connected,
    /// The connection is gone, or could not be made: why. The link tries again.
    Lost(String),
    /// What `live` said, and how long its answer took.
    Live {
        view: Box<LiveView>,
        round_trip: Duration,
    },
    Story(Box<StoryState>),
    /// New warnings and errors of the game's log, oldest first.
    Log(Vec<LogEntry>),
    Done(Done),
    /// The game refused a command, with its message.
    Failed {
        command: &'static str,
        message: String,
    },
}

enum Message {
    Run(Command),
    Close,
}

/// A client on its own thread. Dropping it drops the preview it put on, then ends the thread.
pub struct LiveLink {
    commands: Sender<Message>,
    events: Receiver<Event>,
    ended: Receiver<()>,
    worker: Option<JoinHandle<()>>,
}

impl LiveLink {
    /// Starts connecting to the game.
    pub fn start(endpoint: Endpoint) -> Self {
        Self::start_with(endpoint, LINK_POLL, RECONNECT)
    }

    /// With its own pace, for the tests.
    pub fn start_with(endpoint: Endpoint, poll: Duration, reconnect: Duration) -> Self {
        let (commands, inbox) = mpsc::channel();
        let (outbox, events) = mpsc::channel();
        let (end, ended) = mpsc::channel();
        let worker = Worker {
            endpoint,
            client: None,
            events: outbox,
            poll,
            reconnect,
            next_poll: Instant::now(),
            follow_story: false,
            next_story: Instant::now(),
            log_seen: None,
            previewing: false,
            last_failure: None,
        };
        let worker = std::thread::Builder::new()
            .name("mapper-live".into())
            .spawn(move || {
                worker.run(&inbox);
                let _ = end.send(());
            })
            .ok();
        Self {
            commands,
            events,
            ended,
            worker,
        }
    }

    pub fn send(&self, command: Command) {
        let _ = self.commands.send(Message::Run(command));
    }

    /// The events since the last call.
    pub fn events(&self) -> Vec<Event> {
        self.events.try_iter().collect()
    }

    /// Waits up to `timeout` for the next event (for the tests and tools without a frame loop).
    pub fn next_event(&self, timeout: Duration) -> Option<Event> {
        self.events.recv_timeout(timeout).ok()
    }
}

impl Drop for LiveLink {
    fn drop(&mut self) {
        let _ = self.commands.send(Message::Close);
        // The thread may be waiting on an answer; it is left to end on its own after a while.
        if self.ended.recv_timeout(CLOSE_WAIT).is_ok()
            && let Some(worker) = self.worker.take()
        {
            let _ = worker.join();
        }
    }
}

struct Worker {
    endpoint: Endpoint,
    client: Option<LiveClient>,
    events: Sender<Event>,
    poll: Duration,
    reconnect: Duration,
    next_poll: Instant,
    follow_story: bool,
    next_story: Instant,
    /// The newest log entry read; None before the first read of this game.
    log_seen: Option<u64>,
    /// Whether a preview this link sent is on.
    previewing: bool,
    /// The last connection failure told, so a game that stays away is told once.
    last_failure: Option<String>,
}

impl Worker {}

#[cfg(test)]
mod tests;
