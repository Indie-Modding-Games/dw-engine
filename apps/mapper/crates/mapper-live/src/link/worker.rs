//! The link's thread: it connects, asks `live` at a steady pace, reads the log and the story when
//! there is news, runs the commands in order and connects again when the game goes away.

use super::*;

impl Worker {
    pub(super) fn run(mut self, inbox: &Receiver<Message>) {
        loop {
            if self.client.is_none() {
                self.connect();
            }
            let wait = if self.client.is_some() {
                self.next_poll.saturating_duration_since(Instant::now())
            } else {
                self.reconnect
            };
            let mut closing = false;
            match inbox.recv_timeout(wait) {
                Ok(Message::Close) | Err(RecvTimeoutError::Disconnected) => break,
                Ok(Message::Run(first)) => {
                    let mut batch = vec![first];
                    for message in inbox.try_iter() {
                        match message {
                            Message::Run(command) => batch.push(command),
                            Message::Close => closing = true,
                        }
                    }
                    for command in coalesce(batch) {
                        self.run_command(command);
                    }
                }
                Err(RecvTimeoutError::Timeout) => {}
            }
            if closing {
                break;
            }
            if self.client.is_some() && Instant::now() >= self.next_poll {
                self.watch();
            }
        }
        if self.previewing
            && let Some(client) = &mut self.client
        {
            let _ = client.preview_clear();
        }
    }

    fn tell(&self, event: Event) {
        let _ = self.events.send(event);
    }

    pub(super) fn connect(&mut self) {
        match LiveClient::connect(&self.endpoint) {
            Ok(client) => {
                self.client = Some(client);
                self.last_failure = None;
                self.log_seen = None;
                self.previewing = false;
                self.next_poll = Instant::now();
                self.tell(Event::Connected);
            }
            Err(error) => {
                let message = error.to_string();
                if self.last_failure.as_ref() != Some(&message) {
                    self.last_failure = Some(message.clone());
                    self.tell(Event::Lost(message));
                }
            }
        }
    }

    /// An error of a request: a refusal is told; a lost connection is dropped, to connect again.
    fn failed(&mut self, command: &'static str, error: Error) {
        if error.is_lost() {
            self.client = None;
            self.previewing = false;
            let message = error.to_string();
            self.last_failure = Some(message.clone());
            self.tell(Event::Lost(message));
        } else {
            let message = match error {
                Error::Refused { message, .. } => message,
                other => other.to_string(),
            };
            self.tell(Event::Failed { command, message });
        }
    }

    fn run_command(&mut self, command: Command) {
        let name = command.name();
        if let Command::FollowStory(on) = command {
            self.follow_story = on;
            self.next_story = Instant::now();
            return;
        }
        let Some(client) = &mut self.client else {
            self.tell(Event::Failed {
                command: name,
                message: self
                    .last_failure
                    .clone()
                    .unwrap_or_else(|| "not connected".to_owned()),
            });
            return;
        };
        let done = match command {
            Command::Status => client.status().map(Done::Status),
            Command::Reload => client.reload_map(None).map(Done::Reloaded),
            Command::Overlay(on) => client.overlay(on).map(Done::Overlay),
            Command::Preview { map, patch, pack } => client
                .preview_map(&map, &patch, pack.as_deref())
                .map(|applied| Done::Previewed { map, applied }),
            Command::ClearPreview => client.preview_clear().map(Done::PreviewCleared),
            Command::Place(text) => client.place(&text).map(|()| Done::Placed),
            Command::Pause => client.pause().map(|status| Done::Paused(status.paused)),
            Command::Resume => client.resume().map(|status| Done::Paused(status.paused)),
            Command::Advance(ticks) => client.advance(ticks).map(|()| Done::Advanced(ticks)),
            Command::Press { keys, ticks } => {
                let keys: Vec<&str> = keys.iter().map(String::as_str).collect();
                client.press(&keys, ticks).map(|()| Done::Pressed)
            }
            Command::StorySet(write) => client.story_set(write).map(|()| Done::StoryWritten(write)),
            Command::StoryRun(run) => client.story_run(&run).map(|sent| Done::StoryRan {
                script: run.script,
                section: run.section,
                sent,
            }),
            Command::ReadStory => match client.story_state() {
                Ok(story) => {
                    self.tell(Event::Story(Box::new(story)));
                    return;
                }
                Err(error) => Err(error),
            },
            Command::FollowStory(_) => return,
        };
        match done {
            Ok(done) => {
                match &done {
                    Done::Previewed { .. } => self.previewing = true,
                    Done::PreviewCleared(_) | Done::Reloaded(_) => self.previewing = false,
                    _ => {}
                }
                self.tell(Event::Done(done));
            }
            Err(error) => self.failed(name, error),
        }
    }

    /// Asks `live`, then the log's new entries and the story when due.
    fn watch(&mut self) {
        self.next_poll = Instant::now() + self.poll;
        let Some(client) = &mut self.client else {
            return;
        };
        let asked = Instant::now();
        let view = match client.live() {
            Ok(view) => view,
            Err(error) => return self.failed("live", error),
        };
        let round_trip = asked.elapsed();
        // A game started again counts its log from 1 again.
        if self.log_seen.is_some_and(|seen| view.log < seen) {
            self.log_seen = None;
        }
        let new_log = view.log > 0 && self.log_seen.is_none_or(|seen| view.log > seen);
        let _ = self.events.send(Event::Live {
            view: Box::new(view),
            round_trip,
        });
        if new_log {
            match client.log_tail(self.log_seen) {
                Ok((entries, next)) => {
                    self.log_seen = Some(next);
                    if !entries.is_empty() {
                        let _ = self.events.send(Event::Log(entries));
                    }
                }
                Err(error) => return self.failed("log_tail", error),
            }
        }
        if self.follow_story && Instant::now() >= self.next_story {
            self.next_story = Instant::now() + STORY_EVERY;
            self.run_command(Command::ReadStory);
        }
    }
}

/// Drops the previews and clears that a later one replaces: only the last preview-or-clear of a
/// batch is sent, at its place.
pub(super) fn coalesce(batch: Vec<Command>) -> Vec<Command> {
    let is_preview =
        |command: &Command| matches!(command, Command::Preview { .. } | Command::ClearPreview);
    let last = batch.iter().rposition(is_preview);
    batch
        .into_iter()
        .enumerate()
        .filter(|(index, command)| !is_preview(command) || Some(*index) == last)
        .map(|(_, command)| command)
        .collect()
}
