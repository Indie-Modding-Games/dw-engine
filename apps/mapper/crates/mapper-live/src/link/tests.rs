use std::io::{BufRead, BufReader, Write};
use std::net::{Ipv4Addr, TcpListener, TcpStream};
use std::sync::{Arc, Mutex};

use serde_json::{Value, json};

use super::worker::coalesce;
use super::*;

const WAIT: Duration = Duration::from_secs(5);

fn preview(map: &str) -> Command {
    Command::Preview {
        map: map.into(),
        patch: String::new(),
        pack: None,
    }
}

#[test]
fn only_the_last_preview_of_a_batch_is_sent() {
    let batch = vec![
        preview("a"),
        Command::Pause,
        preview("b"),
        Command::ClearPreview,
        Command::Advance(1),
        preview("c"),
    ];
    assert_eq!(
        coalesce(batch),
        vec![Command::Pause, Command::Advance(1), preview("c")]
    );
    assert_eq!(
        coalesce(vec![preview("a"), Command::ClearPreview]),
        vec![Command::ClearPreview]
    );
}

/// A fake game that takes any number of clients at once, each on its own thread, and answers
/// `live` with a tick that grows and a log number of 2, and `log_tail` with two entries. It
/// keeps the requests seen with the client's number, from 1.
struct FakeGame {
    port: u16,
    seen: Arc<Mutex<Vec<(u64, Value)>>>,
}

impl FakeGame {
    fn start() -> Self {
        let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        let port = listener.local_addr().unwrap().port();
        let seen = Arc::new(Mutex::new(Vec::new()));
        let log = seen.clone();
        std::thread::spawn(move || {
            for (client, stream) in (1u64..).zip(listener.incoming()) {
                let Ok(stream) = stream else { return };
                let log = log.clone();
                std::thread::spawn(move || serve(client, stream, &log, u64::MAX));
            }
        });
        Self { port, seen }
    }

    fn commands_of(&self, client: u64) -> Vec<String> {
        self.seen
            .lock()
            .unwrap()
            .iter()
            .filter(|(who, _)| *who == client)
            .map(|(_, request)| request["cmd"].as_str().unwrap_or_default().to_owned())
            .collect()
    }
}

fn serve(client: u64, stream: TcpStream, log: &Mutex<Vec<(u64, Value)>>, limit: u64) {
    let mut reader = BufReader::new(stream.try_clone().unwrap());
    let mut writer = stream;
    let mut line = String::new();
    let mut tick = 0;
    for _ in 0..limit {
        line.clear();
        if reader.read_line(&mut line).unwrap_or(0) == 0 {
            return;
        }
        let request: Value = serde_json::from_str(&line).unwrap();
        tick += 1;
        let mut reply = match request["cmd"].as_str() {
            Some("live") => json!({"tick": tick, "mode": "field", "map": "area_a",
                "log": 2, "player": {"x": 1, "y": 0, "z": 2, "yaw": 0}, "npcs": []}),
            Some("log_tail") => json!({"next": 2, "entries": [
                {"seq": 1, "level": "warning", "text": "first"},
                {"seq": 2, "level": "error", "text": "second"}]}),
            Some("preview_map") => json!({"map": "area_a", "applied": "reentered"}),
            Some("preview_clear") => json!({"map": "area_a", "cleared": true}),
            Some("story_set") => {
                json!({"ok": false, "error": "story_set: a story script runs"})
            }
            _ => json!({}),
        };
        reply["id"] = request["id"].clone();
        if reply.get("ok").is_none() {
            reply["ok"] = json!(true);
        }
        log.lock().unwrap().push((client, request));
        if writeln!(writer, "{reply}").is_err() {
            return;
        }
    }
}

/// The events until one matches, or panics after a while.
fn wait_for(link: &LiveLink, mut wanted: impl FnMut(&Event) -> bool) -> Vec<Event> {
    let mut events = Vec::new();
    let until = Instant::now() + WAIT;
    while Instant::now() < until {
        if let Some(event) = link.next_event(Duration::from_millis(50)) {
            let found = wanted(&event);
            events.push(event);
            if found {
                return events;
            }
        }
    }
    panic!("the event never came; got {events:?}");
}

fn fast_link(port: u16) -> LiveLink {
    LiveLink::start_with(
        Endpoint::Tcp(port),
        Duration::from_millis(20),
        Duration::from_millis(50),
    )
}

#[test]
fn watches_the_game_reads_its_log_once_and_runs_commands() {
    let game = FakeGame::start();
    let link = fast_link(game.port);
    let events = wait_for(&link, |event| matches!(event, Event::Log(_)));
    assert_eq!(events.first(), Some(&Event::Connected));
    let Some(Event::Live { view, .. }) = events.iter().find(|e| matches!(e, Event::Live { .. }))
    else {
        panic!("no live view: {events:?}");
    };
    assert_eq!(view.map(), Some("area_a"));
    assert_eq!(view.player.unwrap().z, 2.0);
    let Some(Event::Log(entries)) = events.last() else {
        unreachable!()
    };
    assert_eq!(entries.len(), 2);

    link.send(Command::StorySet(StoryWrite::Trigger {
        number: 3,
        on: true,
    }));
    let events = wait_for(&link, |event| matches!(event, Event::Failed { .. }));
    assert_eq!(
        events.last(),
        Some(&Event::Failed {
            command: "story_set",
            message: "story_set: a story script runs".into()
        })
    );
    // The log is not read again while its newest entry stays the same.
    wait_for(
        &link,
        |event| matches!(event, Event::Live { view, .. } if view.tick > 6),
    );
    assert_eq!(
        game.commands_of(1)
            .iter()
            .filter(|command| *command == "log_tail")
            .count(),
        1
    );

    link.send(preview("area_a"));
    wait_for(&link, |event| {
        matches!(event, Event::Done(Done::Previewed { .. }))
    });
    // Dropping the link drops the preview it put on.
    drop(link);
    let commands = game.commands_of(1);
    assert_eq!(commands.last().map(String::as_str), Some("preview_clear"));
}

#[test]
fn connects_again_when_the_game_comes_back() {
    // Nothing listens yet: the link says so once and keeps trying.
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let port = listener.local_addr().unwrap().port();
    drop(listener);
    let link = fast_link(port);
    let first = wait_for(&link, |event| matches!(event, Event::Lost(_)));
    assert_eq!(first.len(), 1);
    std::thread::sleep(Duration::from_millis(200));
    assert!(
        link.events().is_empty(),
        "a game that stays away is told once"
    );
    link.send(Command::Pause);
    assert!(matches!(
        link.next_event(WAIT),
        Some(Event::Failed {
            command: "pause",
            ..
        })
    ));

    // The game comes up on that port; it closes its first client after three answers.
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, port)).unwrap();
    let seen = Arc::new(Mutex::new(Vec::new()));
    let log = seen.clone();
    std::thread::spawn(move || {
        for (client, stream) in (1u64..).zip(listener.incoming()) {
            let Ok(stream) = stream else { return };
            let log = log.clone();
            let limit = if client == 1 { 3 } else { u64::MAX };
            std::thread::spawn(move || serve(client, stream, &log, limit));
        }
    });
    wait_for(&link, |event| *event == Event::Connected);
    wait_for(&link, |event| matches!(event, Event::Lost(_)));
    wait_for(&link, |event| *event == Event::Connected);
    wait_for(&link, |event| matches!(event, Event::Live { .. }));
    let clients: Vec<u64> = seen.lock().unwrap().iter().map(|(who, _)| *who).collect();
    assert!(clients.contains(&2), "{clients:?}");
}

#[test]
fn two_clients_talk_to_the_same_game_at_once() {
    let game = FakeGame::start();
    let link = fast_link(game.port);
    wait_for(&link, |event| matches!(event, Event::Live { .. }));
    // Another tool on the same game, while the link keeps watching.
    let mut tool = LiveClient::connect(&Endpoint::Tcp(game.port)).unwrap();
    for _ in 0..5 {
        assert_eq!(tool.live().unwrap().map(), Some("area_a"));
        tool.pause().unwrap();
    }
    wait_for(
        &link,
        |event| matches!(event, Event::Live { view, .. } if view.tick > 5),
    );
    let tool_commands = game.commands_of(2);
    assert_eq!(tool_commands.len(), 10, "{tool_commands:?}");
    assert!(game.commands_of(1).iter().all(|command| command != "pause"));
}
