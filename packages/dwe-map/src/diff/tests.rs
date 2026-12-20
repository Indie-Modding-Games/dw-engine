use super::*;
use crate::patch::{MapPatchText, patch_map_document, tests::fixture_map};

fn fixture() -> MapDocument {
    MapDocument::parse("testa01", &fixture_map("null")).unwrap()
}

/// Applies a written patch to the floor as the engine would.
fn applied(floor: &MapDocument, patch: &Value) -> MapDocument {
    let text = MapPatchText {
        pack: "mod_a".to_owned(),
        base_rights: false,
        file: "mod_a/map/testa01/patch.yaml".to_owned(),
        text: patch_text(patch),
    };
    crate::patch::check_map_patch(&text.text).unwrap();
    patch_map_document("testa01", &floor.to_yaml(), &[text]).unwrap()
}

fn same(a: &MapDocument, b: &MapDocument) -> bool {
    a.to_tree() == b.to_tree()
}

#[test]
fn no_edit_is_no_patch() {
    let floor = fixture();
    assert_eq!(diff_patch(&floor, &floor.clone()), None);
}

#[test]
fn a_patch_holds_only_what_changed_and_gives_the_edit_back() {
    let floor = fixture();
    let mut edited = floor.clone();
    edited.warps[0].target_exit = 4;
    edited.warps[0].spawn.x = 120;
    edited.camera.projection = 1900;
    edited.collision.set(Cell::new(30, 40), 128);
    edited.collision.set(Cell::new(31, 40), 128);
    edited.collision.set(Cell::new(30, 41), 128);
    edited.collision.set(Cell::new(31, 41), 128);
    edited.collision.set(Cell::new(50, 50), 112);
    let patch = diff_patch(&floor, &edited).unwrap();
    let text = patch_text(&patch);
    assert_eq!(
        text,
        "camera:\n  projection: 1900\nwarps:\n- exit: 0\n  spawn:\n    x: 120\n    y: 0\n    z: -2425\n  \
         target_exit: 4\ncollision:\n  cells:\n  - column: 30\n    row: 40\n    width: 2\n    height: 2\n    \
         value: 128\n  - column: 50\n    row: 50\n    value: 112\n"
    );
    assert!(same(&applied(&floor, &patch), &edited));
}

#[test]
fn npc_fields_by_place_and_their_other_fields() {
    let floor =
        MapDocument::parse("testa01", &crate::patch::tests::fixture_map_with_npc()).unwrap();
    let mut edited = floor.clone();
    edited.npcs[0].position.z = -900;
    edited.npcs[0]
        .waypoints
        .push(crate::document::RawVec3 { x: 1, y: 0, z: 2 });
    edited.npcs[0].ai_sections[1] = 1;
    edited.npcs[0].other.insert("hp".into(), Value::from(321));
    let patch = diff_patch(&floor, &edited).unwrap();
    let npc = &patch["npcs"][0];
    assert_eq!(npc["index"], Value::from(0));
    let keys: Vec<_> = npc
        .as_mapping()
        .unwrap()
        .keys()
        .filter_map(Value::as_str)
        .collect();
    assert_eq!(
        keys,
        ["index", "position", "ai_sections", "waypoints", "hp"]
    );
    assert!(same(&applied(&floor, &patch), &edited));
}

#[test]
fn many_rectangles_turn_into_the_whole_grid() {
    let floor = fixture();
    let mut edited = floor.clone();
    // A checkerboard: every cell its own rectangle.
    for row in 10..30 {
        for column in 10..30 {
            if (row + column) % 2 == 0 {
                edited.collision.set(Cell::new(column, row), 51);
            }
        }
    }
    assert!(changed_rectangles(&floor, &edited).len() > MOST_RECTANGLES);
    let patch = diff_patch(&floor, &edited).unwrap();
    assert!(patch["collision"]["grid"].is_mapping());
    assert!(same(&applied(&floor, &patch), &edited));
}

#[test]
fn rectangles_cover_every_changed_cell_once() {
    let floor = fixture();
    let mut edited = floor.clone();
    for (column, row, value) in [(5, 5, 51), (6, 5, 51), (7, 5, 52), (5, 6, 51), (6, 6, 51)] {
        edited.collision.set(Cell::new(column, row), value);
    }
    let rectangles = changed_rectangles(&floor, &edited);
    assert_eq!(
        rectangles,
        [
            CellRect {
                column: 5,
                row: 5,
                width: 2,
                height: 2,
                value: 51
            },
            CellRect {
                column: 7,
                row: 5,
                width: 1,
                height: 1,
                value: 52
            },
        ]
    );
}
