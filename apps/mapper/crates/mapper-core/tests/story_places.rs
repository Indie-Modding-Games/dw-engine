//! The places a map keeps over the same synthetic content: NPC slots added and removed, doors and
//! the toilet, moving between maps and reverting.

use dwe_map::save::SaveMode;
use dwe_map::table::MapToilet;
use dwe_story::EventKind;
use dwe_story::edit::StmtPath;
use mapper_core::{Action, StoryEdit};

mod story_fixture;
use story_fixture::*;

#[test]
fn a_new_npc_slot_is_spawned_and_the_map_saves_whole() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = with_target(dir.path());
    mapper.apply(Action::AddNpc(None));
    let map = mapper.map.as_ref().unwrap();
    assert_eq!(map.document.npcs.len(), 2);
    assert_eq!(
        map.document.npcs[1]
            .other
            .get("hp")
            .and_then(|v| v.as_i64()),
        Some(5)
    );
    let entry = map.drafts.scripts.get(&0).unwrap().file.write();
    // Right after set_script, before the guard that ends the section early.
    let load = entry.find(
        "story.set_script(1, 0) -- script, map\n      story.load_species_model(3)\n      story.spawn_npc(3, 1, 1) -- species, slot, autotalk",
    );
    assert!(
        load.is_some_and(|at| at < entry.find("if story.trigger(20)").unwrap()),
        "{entry}"
    );
    assert!(
        mapper
            .events()
            .iter()
            .any(|event| event.kind == EventKind::Talk { slot: 1 })
    );
    // One undo step takes both away.
    mapper.apply(Action::Undo);
    assert_eq!(mapper.map.as_ref().unwrap().document.npcs.len(), 1);
    assert!(mapper.map.as_ref().unwrap().drafts.scripts.is_empty());
    mapper.apply(Action::Redo);
    mapper.apply(Action::Save(SaveMode::Patch));
    assert!(
        mapper.save_problems.is_empty() && mapper.story_problems.is_empty(),
        "{:?} {:?}",
        mapper.save_problems,
        mapper.story_problems
    );
    let pack = dir.path().join("mods/mine");
    assert!(pack.join("map/area_a/data.yaml").exists());
    assert!(!pack.join("map/area_a/patch.yaml").exists());
    assert!(pack.join("story/patches/mine_000.lua").exists());
    assert_eq!(mapper.map.as_ref().unwrap().document.npcs.len(), 2);

    // The last slot goes, with its spawn.
    mapper.apply(Action::RemoveNpc);
    assert_eq!(mapper.map.as_ref().unwrap().document.npcs.len(), 1);
    let entry = mapper
        .map
        .as_ref()
        .unwrap()
        .drafts
        .scripts
        .get(&0)
        .unwrap()
        .file
        .write();
    assert!(!entry.contains("spawn_npc(3, 1, 1)"));
    assert!(entry.contains("spawn_npc(3, 0, 1)"));
}

#[test]
fn doors_and_the_toilet_save_into_the_table() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = with_target(dir.path());
    let mut door = mapper.places().doors[0].clone();
    door.position.x = 900;
    mapper.apply(Action::SetDoor { slot: 0, door });
    mapper.apply(Action::SetToilet(Some(MapToilet {
        index: 0,
        x1: 1,
        z1: 2,
        x2: 3,
        z2: 4,
    })));
    assert_eq!(mapper.places().doors.len(), 6);
    assert_eq!(mapper.places().toilet.unwrap().x2, 3);
    mapper.apply(Action::Undo);
    assert_eq!(mapper.places().toilet.unwrap().x2, -300);
    mapper.apply(Action::Redo);
    mapper.apply(Action::Save(SaveMode::Patch));
    assert!(
        mapper.story_problems.is_empty(),
        "{:?}",
        mapper.story_problems
    );
    let table = std::fs::read_to_string(dir.path().join("mods/mine/data/maps.yaml")).unwrap();
    assert!(table.contains("id: area_a"));
    // area_a shared door set 0 with area_b: it got a set of its own.
    let content = mapper.content.as_ref().unwrap();
    assert_eq!(content.table.find("area_a").unwrap().doors, Some(1));
    assert_eq!(content.table.find("area_b").unwrap().doors, Some(0));
    assert_eq!(mapper.places().doors[0].position.x, 900);
    assert_eq!(mapper.places().toilet.unwrap().z2, 4);
}

#[test]
fn moves_between_maps_and_reverts() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    mapper.apply(Action::OpenAdjacentMap { later: true });
    assert_eq!(mapper.map.as_ref().unwrap().document.id, "area_b");
    mapper.apply(Action::OpenAdjacentMap { later: true });
    assert_eq!(mapper.map.as_ref().unwrap().document.id, "area_a");
    mapper.apply(Action::AddNpc(None));
    assert!(mapper.is_dirty());
    mapper.apply(Action::Revert);
    assert!(!mapper.is_dirty());
    assert_eq!(mapper.map.as_ref().unwrap().document.npcs.len(), 1);
}

#[test]
fn edits_show_before_a_target_is_chosen() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    mapper.apply(Action::OpenSection {
        script: 1,
        section: 0x33,
    });
    mapper.apply(Action::EditStory(StoryEdit::Remove(StmtPath::top(0))));
    assert!(!code(&mapper).contains("story.trigger(12)"));
    assert_eq!(mapper.open_origin(), Some("mapper (unsaved)".into()));
}
