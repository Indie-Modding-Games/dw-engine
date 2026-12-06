//! A connection to the game's channel that asks one thing at a time and waits for its answer.

use std::io::{BufRead, BufReader, Write};
use std::net::{Ipv4Addr, SocketAddr, TcpStream};
use std::time::Duration;

use serde_json::{Map, Value, json};

use crate::answers::{
    GameStatus, LiveView, LogEntry, PreviewApplied, ReloadedMap, StoryRun, StoryState, StoryWrite,
    non_empty,
};
use crate::{Endpoint, Error, Result};

/// How long a request waits for its answer (a debug build of the game takes seconds to load a map).
const ANSWER_TIMEOUT: Duration = Duration::from_secs(30);

/// The exits a map has: `reload_map` takes 0 to 9.
pub const MOST_EXITS: i32 = 10;

trait Channel: std::io::Read + Write + Send {}
impl<T: std::io::Read + Write + Send> Channel for T {}

/// A connection to the game's channel.
pub struct LiveClient {
    writer: Box<dyn Channel>,
    reader: BufReader<Box<dyn Channel>>,
    next_id: u64,
}

impl LiveClient {
    pub fn connect(endpoint: &Endpoint) -> Result<Self> {
        let (writer, reader): (Box<dyn Channel>, Box<dyn Channel>) = match endpoint {
            Endpoint::Tcp(port) => {
                let address = SocketAddr::from((Ipv4Addr::LOCALHOST, *port));
                let stream = TcpStream::connect_timeout(&address, ANSWER_TIMEOUT)?;
                stream.set_read_timeout(Some(ANSWER_TIMEOUT))?;
                stream.set_nodelay(true)?;
                (Box::new(stream.try_clone()?), Box::new(stream))
            }
            #[cfg(unix)]
            Endpoint::Unix(path) => {
                let stream = std::os::unix::net::UnixStream::connect(path)?;
                stream.set_read_timeout(Some(ANSWER_TIMEOUT))?;
                (Box::new(stream.try_clone()?), Box::new(stream))
            }
            #[cfg(not(unix))]
            Endpoint::Unix(_) => {
                return Err(Error::Io(std::io::Error::new(
                    std::io::ErrorKind::Unsupported,
                    "this system has no Unix sockets: start the game with --control tcp:<port>",
                )));
            }
        };
        Ok(Self {
            writer,
            reader: BufReader::new(reader),
            next_id: 1,
        })
    }

    /// Sends a command with its fields and waits for its answer; an answer with `"ok": false` is
    /// an error with the game's message.
    pub fn request(
        &mut self,
        command: &str,
        fields: Map<String, Value>,
    ) -> Result<Map<String, Value>> {
        let id = self.next_id;
        self.next_id += 1;
        let mut request = Map::new();
        request.insert("id".into(), json!(id));
        request.insert("cmd".into(), json!(command));
        request.extend(fields);
        let mut line = Value::Object(request).to_string();
        line.push('\n');
        self.writer.write_all(line.as_bytes())?;
        self.writer.flush()?;
        loop {
            let mut answer = String::new();
            if self.reader.read_line(&mut answer)? == 0 {
                return Err(Error::Closed);
            }
            let Ok(Value::Object(answer)) = serde_json::from_str::<Value>(&answer) else {
                return Err(Error::BadAnswer(answer.trim().to_owned()));
            };
            // Answers to older requests (one that timed out) are skipped.
            if answer.get("id") != Some(&json!(id)) {
                // A game with all its clients taken says so once, without an id, and closes.
                if answer.get("id") == Some(&Value::Null)
                    && answer.get("ok") == Some(&Value::Bool(false))
                {
                    return Err(refusal(command, &answer));
                }
                continue;
            }
            if answer.get("ok") != Some(&Value::Bool(true)) {
                return Err(refusal(command, &answer));
            }
            return Ok(answer);
        }
    }

    pub fn status(&mut self) -> Result<GameStatus> {
        Ok(GameStatus::read(&self.request("status", Map::new())?))
    }

    /// The game's state and its characters (the channel's `live`).
    pub fn live(&mut self) -> Result<LiveView> {
        let answer = self.request("live", Map::new())?;
        serde_json::from_value(Value::Object(answer))
            .map_err(|error| Error::BadAnswer(error.to_string()))
    }

    /// Asks the game to list its packs' files again and to read the current map again from them,
    /// then re-enter it where the player stands or, with an exit (0 to 9), by that exit (the
    /// channel's `reload_map`).
    pub fn reload_map(&mut self, exit: Option<i32>) -> Result<ReloadedMap> {
        let mut fields = Map::new();
        if let Some(exit) = exit {
            if !(0..MOST_EXITS).contains(&exit) {
                return Err(Error::Refused {
                    command: "reload_map".to_owned(),
                    message: format!("exit {exit} is not 0 to {}", MOST_EXITS - 1),
                });
            }
            fields.insert("exit".into(), json!(exit));
        }
        let answer = self.request("reload_map", fields)?;
        Ok(ReloadedMap {
            map: non_empty(answer.get("map")).unwrap_or_default(),
            exit: answer
                .get("exit")
                .and_then(Value::as_i64)
                .and_then(|exit| i32::try_from(exit).ok()),
        })
    }

    /// Asks the game to list its packs' files again (the channel's `rescan`).
    pub fn rescan(&mut self) -> Result<()> {
        self.request("rescan", Map::new()).map(|_| ())
    }

    /// Turns the game's map debug overlay on or off, or toggles it with None; answers whether it
    /// is on now (the channel's `overlay`).
    pub fn overlay(&mut self, on: Option<bool>) -> Result<bool> {
        let mut fields = Map::new();
        if let Some(on) = on {
            fields.insert("on".into(), json!(on));
        }
        let answer = self.request("overlay", fields)?;
        Ok(answer
            .get("overlay")
            .and_then(Value::as_bool)
            .unwrap_or(false))
    }

    /// The story's triggers, variables and running sections (the channel's `story_state`).
    pub fn story_state(&mut self) -> Result<StoryState> {
        Ok(StoryState::read(&self.request("story_state", Map::new())?))
    }

    /// Shows the map with a patch over it, in memory only (the channel's `preview_map`): `patch`
    /// is the text of a map patch (apps/docs/formats/maps.md, "Parches"), `pack` the pack the edit is
    /// for, whose rights it takes.
    pub fn preview_map(
        &mut self,
        map: &str,
        patch: &str,
        pack: Option<&str>,
    ) -> Result<PreviewApplied> {
        let mut fields = Map::new();
        fields.insert("map".into(), json!(map));
        fields.insert("patch".into(), json!(patch));
        if let Some(pack) = pack {
            fields.insert("pack".into(), json!(pack));
        }
        let answer = self.request("preview_map", fields)?;
        Ok(match answer.get("applied").and_then(Value::as_str) {
            Some("collision") => PreviewApplied::Collision,
            _ => PreviewApplied::Reentered,
        })
    }

    /// Drops the preview, showing the packs' map again; answers whether there was one.
    pub fn preview_clear(&mut self) -> Result<bool> {
        let answer = self.request("preview_clear", Map::new())?;
        Ok(answer
            .get("cleared")
            .and_then(Value::as_bool)
            .unwrap_or(false))
    }

    /// The warnings and errors the game logged after `since` (all it keeps with None), and the
    /// number of the newest one.
    pub fn log_tail(&mut self, since: Option<u64>) -> Result<(Vec<LogEntry>, u64)> {
        let mut fields = Map::new();
        if let Some(since) = since {
            fields.insert("since".into(), json!(since));
        }
        let answer = self.request("log_tail", fields)?;
        let next = answer.get("next").and_then(Value::as_u64).unwrap_or(0);
        let entries = answer
            .get("entries")
            .cloned()
            .map(serde_json::from_value::<Vec<LogEntry>>)
            .transpose()
            .map_err(|error| Error::BadAnswer(error.to_string()))?
            .unwrap_or_default();
        Ok((entries, next))
    }

    /// Writes a story trigger or variable (the channel's `story_set`).
    pub fn story_set(&mut self, write: StoryWrite) -> Result<()> {
        let mut fields = Map::new();
        let (kind, number, value) = match write {
            StoryWrite::Trigger { number, on } => ("trigger", number, json!(on)),
            StoryWrite::Variable { number, value } => ("var", number, json!(value)),
        };
        fields.insert("kind".into(), json!(kind));
        fields.insert("number".into(), json!(number));
        fields.insert("value".into(), json!(value));
        self.request("story_set", fields).map(|_| ())
    }

    /// Starts a story section (the channel's `story_run`): with `code`, that code runs in place
    /// of the section's own, once. Answers whether the game took the code.
    pub fn story_run(&mut self, run: &StoryRun) -> Result<bool> {
        let mut fields = Map::new();
        fields.insert("script".into(), json!(run.script));
        fields.insert("section".into(), json!(run.section));
        if let Some(code) = &run.code {
            fields.insert("code".into(), json!(code));
        }
        let answer = self.request("story_run", fields)?;
        Ok(answer.get("sent").and_then(Value::as_bool).unwrap_or(false))
    }

    /// Puts a character somewhere: `place("<who> <x> <z> <rotation>")` in the original's units
    /// and axes (apps/game/src/place_command.hpp).
    pub fn place(&mut self, text: &str) -> Result<()> {
        let mut fields = Map::new();
        fields.insert("text".into(), json!(text));
        self.request("place", fields).map(|_| ())
    }

    pub fn pause(&mut self) -> Result<GameStatus> {
        Ok(GameStatus::read(&self.request("pause", Map::new())?))
    }

    pub fn resume(&mut self) -> Result<GameStatus> {
        Ok(GameStatus::read(&self.request("resume", Map::new())?))
    }

    /// Runs that many ticks (all of them while paused); answers once they ran.
    pub fn advance(&mut self, ticks: u64) -> Result<()> {
        let mut fields = Map::new();
        fields.insert("ticks".into(), json!(ticks));
        self.request("advance", fields).map(|_| ())
    }

    /// Holds keys for some ticks, after the presses already queued (`space` confirms).
    pub fn press(&mut self, keys: &[&str], ticks: u64) -> Result<()> {
        let mut fields = Map::new();
        fields.insert("keys".into(), json!(keys));
        fields.insert("ticks".into(), json!(ticks));
        self.request("press", fields).map(|_| ())
    }
}

fn refusal(command: &str, answer: &Map<String, Value>) -> Error {
    let message = answer
        .get("error")
        .and_then(Value::as_str)
        .unwrap_or("no reason given")
        .to_owned();
    Error::Refused {
        command: command.to_owned(),
        message,
    }
}

#[cfg(test)]
mod tests;
