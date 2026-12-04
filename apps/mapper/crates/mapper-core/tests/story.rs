//! The story side of the editor driven headless over a synthetic content folder (neutral ids,
//! numbers and lines): the events of a map, the section editor's edits with undo, the story patch
//! and the lines a save writes, and the event test.

use dwe_map::save::SaveMode;
use dwe_story::edit::{StmtPath, call_of_mut, new_command, stmt_at};
use dwe_story::needs::Need;
use dwe_story::{EventKind, Expr};
use mapper_core::{Action, Mapper, Message, StoryEdit};

mod story_fixture;
use story_fixture::*;

/// Opens section 0x33 of script 1 and makes five edits: a condition, a line moved to a new key,
/// a new `set_trigger`, a new line and a line changed. Returns the code before them.
fn edit_section(mapper: &mut Mapper) -> String {
    mapper.apply(Action::OpenSection {
        script: 1,
        section: 0x33,
    });
    assert_eq!(mapper.open_origin(), None);
    let original = code(mapper);
    mapper.apply(Action::EditStory(StoryEdit::SetCondition {
        at: StmtPath::top(0),
        arm: 0,
        condition: Expr::story_call("trigger", vec![Expr::Number(13)]),
    }));
    let mut line = stmt_at(mapper.open_code().unwrap(), &StmtPath::top(1))
        .unwrap()
        .clone();
    call_of_mut(&mut line).unwrap().1[0] = Expr::Str(mapper.free_text_key(1));
    mapper.apply(Action::EditStory(StoryEdit::Replace {
        at: StmtPath::top(1),
        stmt: line,
    }));
    let mut set = new_command(dwe_story::commands::command("set_trigger").unwrap());
    call_of_mut(&mut set).unwrap().1[0] = Expr::Number(20);
    mapper.apply(Action::EditStory(StoryEdit::Insert {
        at: StmtPath::top(2),
        stmt: set,
    }));
    mapper.apply(Action::SetText {
        key: "story_001.text.0003".into(),
        text: "A new line".into(),
    });
    mapper.apply(Action::SetText {
        key: "story_001.text.0001".into(),
        text: "Line one, edited".into(),
    });
    original
}

#[test]
fn lists_the_events_of_a_map() {
    let dir = tempfile::tempdir().unwrap();
    let mapper = opened(dir.path());
    let events = mapper.events();
    let kinds: Vec<(EventKind, u16, u16)> = events
        .iter()
        .map(|event| (event.kind, event.script, event.section))
        .collect();
    assert_eq!(
        kinds,
        vec![
            (EventKind::MapEntry, 0, 0),
            (EventKind::MapLoaded, 1, 0xfe),
            (EventKind::Step, 1, 51),
            (EventKind::Talk { slot: 0 }, 1, 2),
        ]
    );
    let step = &events[2];
    assert_eq!(step.cells.len(), 2);
    assert!(step.exists);
    assert_eq!(step.jumps.len(), 1);
    assert_eq!(step.jumps[0].to_map.as_deref(), Some("area_b"));
    assert_eq!(mapper.text_of("story_001.text.0002"), Some("Line two"));
}

#[test]
fn edits_a_section_with_undo() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = with_target(dir.path());
    let original = edit_section(&mut mapper);
    assert_eq!(mapper.open_origin(), Some("mine (unsaved)".into()));
    assert!(code(&mapper).contains("story.trigger(13)"));
    assert!(code(&mapper).contains("story.show_textbox(\"story_001.text.0003\")"));
    assert_eq!(mapper.text_of("story_001.text.0003"), Some("A new line"));
    // The events read the drafts.
    let step = mapper.events().iter().find(|e| e.section == 0x33).unwrap();
    assert_eq!(
        step.patched_by.as_deref(),
        Some("mine:story/patches/mine_001")
    );

    // Undo all, redo all.
    for _ in 0..5 {
        mapper.apply(Action::Undo);
    }
    assert_eq!(code(&mapper), original);
    assert_eq!(mapper.open_origin(), None);
    assert_eq!(mapper.text_of("story_001.text.0001"), Some("Line one"));
    assert!(!mapper.is_dirty());
    for _ in 0..5 {
        mapper.apply(Action::Redo);
    }
    assert!(code(&mapper).contains("story.set_trigger(20)"));
}

#[test]
fn a_section_edit_saves_as_a_patch_and_a_revert_takes_it_out() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = with_target(dir.path());
    let original = edit_section(&mut mapper);
    mapper.apply(Action::Save(SaveMode::Patch));
    assert!(mapper.save_problems.is_empty() && mapper.story_problems.is_empty());
    assert!(!mapper.is_dirty());
    let pack = dir.path().join("mods/mine");
    let patch = std::fs::read_to_string(pack.join("story/patches/mine_001.lua")).unwrap();
    assert!(patch.starts_with("-- story/patches/mine_001.lua: written by dwe-mapper\n"));
    assert!(patch.contains("[0x0033] = function(original)"));
    assert!(!patch.contains("[0x0002]"));
    let lines = std::fs::read_to_string(pack.join("text/en/story_001.yaml")).unwrap();
    assert_eq!(
        lines,
        "text.0001: \"Line one, edited\"\ntext.0003: \"A new line\"\n"
    );
    // Read back from the packs, the section is the patch's.
    assert_eq!(
        mapper.open_origin(),
        Some("mine:story/patches/mine_001".into())
    );
    assert!(code(&mapper).contains("story.set_trigger(20)"));
    assert_eq!(mapper.text_of("story_001.text.0003"), Some("A new line"));
    // The warp moved under another condition: field/script_warps must be made again, and no
    // dwx is set, so the editor says the command.
    assert!(mapper.messages.iter().any(|message| matches!(message,
        Message::Error(text) if text.contains("script-warps") && text.contains("field/script_warps.yaml"))));

    // Reverting the section takes it out of the patch: the file goes away on save.
    mapper.apply(Action::EditStory(StoryEdit::Revert));
    assert_eq!(code(&mapper), original);
    mapper.apply(Action::Save(SaveMode::Patch));
    assert!(!pack.join("story/patches/mine_001.lua").exists());
}

#[test]
fn a_patch_that_does_not_run_is_refused() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = with_target(dir.path());
    mapper.apply(Action::OpenSection {
        script: 1,
        section: 0x33,
    });
    mapper.apply(Action::EditStory(StoryEdit::SetCode(
        "return routines.at_9999()\n".into(),
    )));
    assert!(!mapper.save(SaveMode::Patch));
    assert!(
        mapper
            .story_problems
            .iter()
            .any(|problem| problem.is_error())
    );
    // Code that does not read is a message, not an edit.
    mapper.messages.clear();
    mapper.apply(Action::EditStory(StoryEdit::SetCode("if then".into())));
    assert!(matches!(&mapper.messages[..], [Message::Error(text)] if text.starts_with("line 1")));
}

#[test]
fn plans_an_event_test() {
    let dir = tempfile::tempdir().unwrap();
    let mapper = opened(dir.path());
    let events = mapper.events();
    let step = mapper.test_plan(&events[2]);
    assert_eq!(step.map, "area_a");
    assert_eq!(
        step.writes,
        vec![Need::Trigger {
            number: 12,
            on: false
        }]
    );
    assert!(step.place.as_deref().unwrap().starts_with("player "));
    assert!(!step.press);
    assert!(!step.to_selected);
    let talk = mapper.test_plan(&events[3]);
    assert!(talk.press);
    // The NPC is there only when the entry section gets to its spawn_npc.
    assert_eq!(
        talk.writes,
        vec![Need::Trigger {
            number: 20,
            on: false
        }]
    );
}

#[test]
fn an_event_test_reaches_the_chosen_line() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    mapper.apply(Action::OpenSection {
        script: 1,
        section: 0x33,
    });
    // The warp inside `if story.var(3) >= 2`.
    mapper.apply(Action::SelectStmt(Some(StmtPath::top(2).child(0, 0))));
    let events = mapper.events();
    let step = mapper.test_plan(&events[2]);
    assert!(step.to_selected);
    assert_eq!(
        step.writes,
        vec![
            Need::Trigger {
                number: 12,
                on: false
            },
            Need::Var {
                number: 3,
                value: 2
            },
        ]
    );
}
