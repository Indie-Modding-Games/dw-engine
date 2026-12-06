use super::*;
use crate::patch::tests::{Packs, fixture_map, stacked};
use crate::world::Cell;

fn table() -> MapTable {
    let value = serde_yaml_ng::from_str(
        "maps:\n- {id: testa01, index: 0}\n- {id: room08, index: 118}\n- {id: room09, index: 119}\n",
    )
    .unwrap();
    MapTable::from_value(value, &Default::default()).unwrap()
}

fn pack<'a>(vfs: &'a Vfs, id: &str) -> &'a MountedPack {
    vfs.packs().iter().find(|pack| pack.id() == id).unwrap()
}

fn plan_for(vfs: &Vfs, target: &str, edit: impl Fn(&mut MapDocument), mode: SaveMode) -> SavePlan {
    let loaded = crate::load_map(vfs, "testa01").unwrap();
    let mut edited = loaded.clone();
    edit(&mut edited);
    plan_save(
        vfs,
        &table(),
        &TriggerBands::default(),
        pack(vfs, target),
        &loaded,
        &edited,
        mode,
    )
}

fn text_of(plan: &SavePlan, file: &str) -> Option<String> {
    plan.changes
        .iter()
        .find(|change| change.path.ends_with(file))
        .and_then(|change| change.text.clone())
}

#[test]
fn a_patch_in_the_top_pack_keeps_its_own_changes_and_adds_the_edit() {
    let packs = stacked();
    let vfs = packs.mount(&["base", "low", "high"]);
    let plan = plan_for(
        &vfs,
        "high",
        |map| {
            map.warps[0].target_exit = 3;
            map.collision.set(Cell::new(30, 40), 128);
        },
        SaveMode::Patch,
    );
    assert!(!plan.has_errors(), "{:?}", plan.problems);
    assert!(plan.problems.is_empty(), "{:?}", plan.problems);
    let text = text_of(&plan, "high/map/testa01/patch.yaml").unwrap();
    assert_eq!(
        text,
        "camera:\n  projection: 1234\nwarps:\n- exit: 0\n  target_exit: 3\ncollision:\n  cells:\n  \
         - column: 30\n    row: 40\n    value: 128\n"
    );
    write_changes(&plan.changes).unwrap();
    let again = crate::load_map(&packs.mount(&["base", "low", "high"]), "testa01").unwrap();
    assert_eq!(again.warps[0].target_exit, 3);
    assert_eq!(again.collision.value(Cell::new(30, 40)), 128);
    assert_eq!(again.camera.projection, 1234);
    assert_eq!(Some(again), plan.result);
}

#[test]
fn a_pack_above_the_target_wins_and_the_save_says_so() {
    let packs = stacked();
    let vfs = packs.mount(&["base", "low", "high"]);
    let plan = plan_for(
        &vfs,
        "low",
        |map| {
            map.camera.projection = 1500;
            map.warps[0].target_exit = 1;
        },
        SaveMode::Patch,
    );
    assert!(!plan.has_errors());
    assert_eq!(
        plan.problems,
        [Problem::Overridden {
            packs: vec!["high".to_owned()]
        }]
    );
    let text = text_of(&plan, "low/map/testa01/patch.yaml").unwrap();
    assert_eq!(
        text,
        "camera:\n  projection: 1500\nwarps:\n- exit: 0\n  target_exit: 1\n"
    );
}

#[test]
fn undoing_a_patch_removes_its_file() {
    let packs = stacked();
    let vfs = packs.mount(&["base", "low", "high"]);
    let plan = plan_for(
        &vfs,
        "low",
        |map| map.warps[0].target_exit = 2,
        SaveMode::Patch,
    );
    assert_eq!(plan.changes.len(), 1);
    assert_eq!(plan.changes[0].text, None);
    write_changes(&plan.changes).unwrap();
    assert!(!packs.dir.path().join("low/map/testa01/patch.yaml").exists());
    // Nothing edited in a pack without a patch: nothing to write.
    let packs = Packs::new();
    packs.pack("base", "base", 0);
    packs.file("base/map/testa01/data.yaml", &fixture_map("null"));
    packs.pack("mine", "mods", 0);
    let vfs = packs.mount(&["base", "mine"]);
    let plan = plan_for(&vfs, "mine", |_| {}, SaveMode::Patch);
    assert!(plan.changes.is_empty());
    assert!(plan.problems.is_empty());
}

#[test]
fn a_whole_save_writes_the_data_and_drops_the_own_patch() {
    let packs = stacked();
    let vfs = packs.mount(&["base", "low", "high"]);
    let plan = plan_for(
        &vfs,
        "high",
        |map| map.warps[0].rotation = 1024,
        SaveMode::WholeData,
    );
    assert!(plan.problems.is_empty(), "{:?}", plan.problems);
    let data = text_of(&plan, "high/map/testa01/data.yaml").unwrap();
    let written = MapDocument::parse("testa01", &data).unwrap();
    assert_eq!(written.warps[0].rotation, 1024);
    assert_eq!(written.warps[0].target_exit, 7);
    assert_eq!(written.camera.projection, 1234);
    assert!(plan.changes.iter().any(|change| {
        change.path.ends_with("high/map/testa01/patch.yaml") && change.text.is_none()
    }));
    write_changes(&plan.changes).unwrap();
    let again = crate::load_map(&packs.mount(&["base", "low", "high"]), "testa01").unwrap();
    assert_eq!(again.patches, Vec::<String>::new());
    assert_eq!(again.warps[0].rotation, 1024);
}

#[test]
fn a_target_below_the_data_is_refused() {
    let packs = stacked();
    packs.file("high/map/testa01/data.yaml", &fixture_map("null"));
    let vfs = packs.mount(&["base", "low", "high"]);
    let plan = plan_for(
        &vfs,
        "low",
        |map| map.warps[0].target_exit = 1,
        SaveMode::Patch,
    );
    assert_eq!(
        plan.problems,
        [Problem::TargetBelowData {
            data_pack: "high".to_owned()
        }]
    );
    assert!(plan.changes.is_empty());
}

#[test]
fn touched_exits_must_lead_somewhere() {
    let packs = stacked();
    let vfs = packs.mount(&["base", "low", "high"]);
    let bands = TriggerBands::default();
    let errors =
        |edit: &dyn Fn(&mut MapDocument)| plan_for(&vfs, "high", edit, SaveMode::Patch).problems;
    // Exit 1 leads nowhere: painting its cells makes a dead warp.
    let value = bands.exit_trigger(1).unwrap();
    assert_eq!(
        errors(&|map| map.collision.set(Cell::new(40, 40), value)),
        [Problem::DeadExit { exit: 1 }]
    );
    assert_eq!(
        errors(&|map| map.warps[1].target_map_id = Some("nowhere".to_owned())),
        [Problem::UnknownMap {
            exit: 1,
            id: "nowhere".to_owned()
        }]
    );
    assert_eq!(
        errors(&|map| map.warps[0].target_map_id = Some("room09".to_owned())),
        [Problem::ExitConflict { exit: 0 }]
    );
    assert_eq!(
        errors(&|map| {
            map.warps[1].target_map_id = Some("room09".to_owned());
            map.warps[1].target_exit = 12;
        }),
        [Problem::BadTargetExit {
            exit: 1,
            target_exit: 12
        }]
    );
    // A pack's map, by id only, is fine.
    assert!(
        errors(&|map| {
            map.warps[1].target_map_id = Some("room09".to_owned());
            map.warps[1].target_exit = 0;
            map.collision.set(Cell::new(40, 40), value);
        })
        .is_empty()
    );
}
