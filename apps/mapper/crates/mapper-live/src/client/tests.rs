use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;

use super::*;
use crate::answers::{Actor, LogLevel, Section, ViewRect};

/// A fake game: answers each request with the given answers, in order, echoing its id.
fn fake_game(answers: Vec<Value>) -> u16 {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let port = listener.local_addr().unwrap().port();
    std::thread::spawn(move || {
        let (stream, _) = listener.accept().unwrap();
        let mut reader = BufReader::new(stream.try_clone().unwrap());
        let mut writer = stream;
        for mut answer in answers {
            let mut line = String::new();
            if reader.read_line(&mut line).unwrap() == 0 {
                return;
            }
            let request: Value = serde_json::from_str(&line).unwrap();
            // A stale answer first, which the client must skip.
            writeln!(writer, "{}", json!({"id": -1, "ok": true})).unwrap();
            answer["id"] = request["id"].clone();
            answer["cmd_seen"] = request["cmd"].clone();
            writeln!(writer, "{answer}").unwrap();
        }
    });
    port
}

#[test]
fn asks_the_status_and_reports_refusals() {
    // The fields as remote_control.cpp writes them.
    let port = fake_game(vec![
        json!({"ok": true, "tick": 42, "paused": true, "mode": "field", "map": "area_a",
               "held": [], "pending": 0, "overlay": true}),
        json!({"ok": true, "tick": 1, "paused": false, "mode": "title", "map": "",
               "held": [], "pending": 0}),
        json!({"ok": false, "error": "reload_map: this game cannot reload its map"}),
    ]);
    let mut client = LiveClient::connect(&Endpoint::Tcp(port)).unwrap();
    assert_eq!(
        client.status().unwrap(),
        GameStatus {
            tick: 42,
            paused: true,
            mode: "field".into(),
            map: Some("area_a".into()),
            overlay: Some(true),
        }
    );
    let before_a_game = client.status().unwrap();
    assert_eq!((before_a_game.map, before_a_game.overlay), (None, None));
    let error = client.reload_map(None).unwrap_err();
    assert!(error.to_string().contains("cannot reload"), "{error}");
    assert!(!error.is_lost());
    let gone = client.status().unwrap_err();
    assert!(gone.is_lost(), "{gone}");
}

/// A fake game that answers every request with `answer(request)` and records the requests.
/// It takes `clients` connections one after the other.
pub(crate) fn echoing_game(
    clients: usize,
    answer: fn(&Value) -> Value,
) -> (u16, std::sync::mpsc::Receiver<Value>) {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let port = listener.local_addr().unwrap().port();
    let (sent, seen) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        for _ in 0..clients {
            let Ok((stream, _)) = listener.accept() else {
                return;
            };
            let mut reader = BufReader::new(stream.try_clone().unwrap());
            let mut writer = stream;
            let mut line = String::new();
            while reader.read_line(&mut line).unwrap_or(0) > 0 {
                let request: Value = serde_json::from_str(&line).unwrap();
                let mut reply = answer(&request);
                reply["id"] = request["id"].clone();
                if reply.get("ok").is_none() {
                    reply["ok"] = json!(true);
                }
                if writeln!(writer, "{reply}").is_err() {
                    break;
                }
                let _ = sent.send(request);
                line.clear();
            }
        }
    });
    (port, seen)
}

#[test]
fn sends_the_editor_commands_as_the_game_reads_them() {
    let (port, seen) = echoing_game(1, |request| match request["cmd"].as_str() {
        Some("reload_map") => json!({"map": "area_a", "exit": request.get("exit").cloned()
            .unwrap_or(Value::Null), "tick": 9}),
        Some("overlay") => json!({"overlay": request.get("on").cloned()
            .unwrap_or(json!(true))}),
        Some("story_run") => json!({"script": request["script"], "section": request["section"],
            "sent": request.get("code").is_some()}),
        Some("story_state") => json!({"tick": 5, "story": {"map": "area_b",
            "triggers": [3, 40], "variables": {"12": 3, "2": -1},
            "script": {"busy": true, "map_script": 7,
                       "sections": [{"script": 7, "section": 2, "lines": [14, 9]}]},
            "stage": "e1", "camera": null}}),
        _ => json!({}),
    });
    let mut client = LiveClient::connect(&Endpoint::Tcp(port)).unwrap();
    let next = || seen.recv_timeout(ANSWER_TIMEOUT).unwrap();

    assert_eq!(
        client.reload_map(None).unwrap(),
        ReloadedMap {
            map: "area_a".into(),
            exit: None
        }
    );
    let request = next();
    assert_eq!(request["cmd"], "reload_map");
    assert!(request.get("exit").is_none());

    assert_eq!(client.reload_map(Some(3)).unwrap().exit, Some(3));
    assert_eq!(next()["exit"], 3);
    assert!(client.reload_map(Some(10)).is_err());

    assert!(!client.overlay(Some(false)).unwrap());
    assert_eq!(next()["on"], false);
    assert!(client.overlay(None).unwrap());
    assert!(next().get("on").is_none());

    client.rescan().unwrap();
    assert_eq!(next()["cmd"], "rescan");

    assert_eq!(
        client.story_state().unwrap(),
        StoryState {
            tick: 5,
            map: Some("area_b".into()),
            triggers: vec![3, 40],
            variables: vec![(2, -1), (12, 3)],
            busy: true,
            map_script: Some(7),
            sections: vec![Section {
                script: 7,
                section: 2,
                lines: vec![14, 9],
            }],
            stage: Some("e1".into()),
        }
    );
    assert_eq!(next()["cmd"], "story_state");

    let mut run = StoryRun {
        script: 7,
        section: 0x33,
        code: None,
    };
    assert!(!client.story_run(&run).unwrap());
    let request = next();
    assert_eq!(
        (&request["cmd"], &request["script"], &request["section"]),
        (&json!("story_run"), &json!(7), &json!(0x33))
    );
    assert!(request.get("code").is_none());
    run.code = Some("return {}".into());
    assert!(client.story_run(&run).unwrap());
    assert_eq!(next()["code"], "return {}");
}

/// The game the live commands talk to: one answer per command.
fn live_game(request: &Value) -> Value {
    match request["cmd"].as_str() {
        Some("live") => json!({"tick": 5120, "paused": false, "mode": "field",
            "map": "area_a", "busy": false, "preview": null, "log": 12,
            "player": {"x": 256, "y": 0, "z": 1285.5, "yaw": 0},
            "partner": null,
            "npcs": [{"id": 11, "x": -839, "y": 0, "z": -2210, "yaw": 0}],
            "view": {"x": 0, "y": 16, "w": 320, "h": 240}}),
        Some("preview_map") => json!({"map": request["map"], "applied":
            if request["patch"].as_str().unwrap().starts_with("collision") { "collision" }
            else { "reentered" }, "tick": 1}),
        Some("preview_clear") => json!({"map": "area_a", "cleared": true}),
        Some("log_tail") => json!({"next": 13, "entries": [
            {"seq": 12, "level": "warning", "text": "a"},
            {"seq": 13, "level": "error", "text": "b"}]}),
        Some("story_set") if request["number"] == 99 => {
            json!({"ok": false, "error": "story_set: a story script runs"})
        }
        Some("pause" | "resume") => json!({"tick": 3, "paused": request["cmd"] == "pause",
            "mode": "field", "map": "area_a"}),
        _ => json!({}),
    }
}

/// A client of `live_game` and what the game reads.
fn live_client() -> (LiveClient, std::sync::mpsc::Receiver<Value>) {
    let (port, seen) = echoing_game(1, live_game);
    (LiveClient::connect(&Endpoint::Tcp(port)).unwrap(), seen)
}

#[test]
fn reads_live_with_the_actors_and_the_view() {
    let (mut client, seen) = live_client();
    let next = || seen.recv_timeout(ANSWER_TIMEOUT).unwrap();

    let live = client.live().unwrap();
    assert_eq!(next()["cmd"], "live");
    assert_eq!(live.map(), Some("area_a"));
    assert_eq!(
        (live.tick, live.log, live.preview.clone()),
        (5120, 12, None)
    );
    let player = live.player.unwrap();
    assert_eq!((player.x, player.z, player.id), (256.0, 1285.5, None));
    assert_eq!(player.facing(), [0.0, 1.0], "yaw 0 faces +Z");
    assert_eq!(live.partner, None);
    assert_eq!(
        live.npcs,
        vec![Actor {
            id: Some(11),
            x: -839.0,
            y: 0.0,
            z: -2210.0,
            yaw: 0.0
        }]
    );
    assert_eq!(
        live.view,
        Some(ViewRect {
            x: 0.0,
            y: 16.0,
            w: 320.0,
            h: 240.0
        })
    );
}

#[test]
fn previews_a_map_edit_and_clears_it() {
    let (mut client, seen) = live_client();
    let next = || seen.recv_timeout(ANSWER_TIMEOUT).unwrap();

    let patch = "collision:\n  cells: []\n";
    assert_eq!(
        client.preview_map("area_a", patch, Some("my_mod")).unwrap(),
        PreviewApplied::Collision
    );
    let request = next();
    assert_eq!(
        (&request["map"], &request["patch"], &request["pack"]),
        (&json!("area_a"), &json!(patch), &json!("my_mod"))
    );
    assert_eq!(
        client.preview_map("area_a", "npcs: []\n", None).unwrap(),
        PreviewApplied::Reentered
    );
    assert!(next().get("pack").is_none());
    assert!(client.preview_clear().unwrap());
    assert_eq!(next()["cmd"], "preview_clear");
}

#[test]
fn reads_the_log_and_writes_the_story() {
    let (mut client, seen) = live_client();
    let next = || seen.recv_timeout(ANSWER_TIMEOUT).unwrap();

    let (entries, newest) = client.log_tail(Some(11)).unwrap();
    assert_eq!(next()["since"], 11);
    assert_eq!(newest, 13);
    assert_eq!(
        entries.iter().map(|entry| entry.level).collect::<Vec<_>>(),
        [LogLevel::Warning, LogLevel::Error]
    );

    client
        .story_set(StoryWrite::Trigger {
            number: 12,
            on: true,
        })
        .unwrap();
    let request = next();
    assert_eq!(
        (&request["kind"], &request["number"], &request["value"]),
        (&json!("trigger"), &json!(12), &json!(true))
    );
    client
        .story_set(StoryWrite::Variable {
            number: 4,
            value: 200,
        })
        .unwrap();
    assert_eq!(next()["kind"], "var");
    let refused = client
        .story_set(StoryWrite::Trigger {
            number: 99,
            on: false,
        })
        .unwrap_err();
    assert!(refused.to_string().contains("script runs"), "{refused}");
    next();
}

#[test]
fn places_pauses_advances_and_presses() {
    let (mut client, seen) = live_client();
    let next = || seen.recv_timeout(ANSWER_TIMEOUT).unwrap();

    client.place("player 100 -200 1024").unwrap();
    assert_eq!(next()["text"], "player 100 -200 1024");
    assert!(client.pause().unwrap().paused);
    next();
    assert!(!client.resume().unwrap().paused);
    next();
    client.advance(6).unwrap();
    assert_eq!(next()["ticks"], 6);
    client.press(&["space"], 4).unwrap();
    let request = next();
    assert_eq!(
        (&request["cmd"], &request["keys"], &request["ticks"]),
        (&json!("press"), &json!(["space"]), &json!(4))
    );
}

#[test]
fn a_game_with_every_client_taken_is_a_refusal() {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let port = listener.local_addr().unwrap().port();
    std::thread::spawn(move || {
        let (mut stream, _) = listener.accept().unwrap();
        // Read first: closing with a request unread would reset the connection.
        BufReader::new(stream.try_clone().unwrap())
            .read_line(&mut String::new())
            .unwrap();
        writeln!(
            stream,
            "{}",
            json!({"id": null, "ok": false,
                   "error": "control: too many clients (4 at most)"})
        )
        .unwrap();
    });
    let mut client = LiveClient::connect(&Endpoint::Tcp(port)).unwrap();
    let error = client.status().unwrap_err();
    assert!(error.to_string().contains("too many clients"), "{error}");
}
