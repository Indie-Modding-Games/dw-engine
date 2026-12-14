use dwe_pack::{PackLocation, PackOrigin};

use super::*;

/// The engine's test map (packages/engine/assets/tests/map_documents.hpp) with neutral
/// numbers: a blocked border, a trigger 'A' (110) at column 10 of row 20 and a trigger 'B' (51)
/// at column 11, three lights, ten exits (exit 0 leads to exit 2 of `room08`) and no NPC.
pub(crate) fn fixture_map(objects: &str) -> String {
    let mut rows = String::new();
    for row in 0..100 {
        let mut cells = vec!['.'; 100];
        cells[0] = '#';
        cells[99] = '#';
        if row == 0 || row == 99 {
            cells = vec!['#'; 100];
        }
        if row == 20 {
            cells[10] = 'A';
            cells[11] = 'B';
        }
        rows += &format!("  - \"{}\"\n", cells.iter().collect::<String>());
    }
    let mut warps = String::new();
    for exit in 0..10 {
        warps += &if exit == 0 {
            "- exit: 0\n  spawn:\n    x: -2400\n    y: 0\n    z: -2425\n  rotation: 3072\n  \
             target_map: 118\n  target_map_id: \"room08\"\n  target_exit: 2\n"
                .to_owned()
        } else {
            format!(
                "- exit: {exit}\n  spawn:\n    x: 0\n    y: 0\n    z: 0\n  rotation: 0\n  \
                 target_map: -1\n  target_map_id: null\n  target_exit: -1\n"
            )
        };
    }
    format!(
        "camera:\n  viewpoint:\n    x: 0\n    y: -4200\n    z: -5900\n  reference:\n    x: 0\n    \
         y: 0\n    z: -250\n  projection: 1800\n\
         lights:\n- direction: {{x: 0, y: 160, z: 90}}\n  color: {{r: 170, g: 170, b: 170}}\n\
         - direction: {{x: 1, y: 1, z: 1}}\n  color: {{r: 0, g: 0, b: 0}}\n\
         - direction: {{x: 1, y: 1, z: 1}}\n  color: {{r: 0, g: 0, b: 0}}\n\
         ambient: {{r: 0, g: 0, b: 0}}\n\
         tiles:\n  width: 3\n  height: 2\n  rows:\n  - \"0 1 -1\"\n  - \"2 3 4\"\n\
         objects: {objects}\n\
         warps:\n{warps}\
         npcs: []\n\
         collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n  \
         - cell: \".\"\n    value: 0\n  - cell: \"A\"\n    value: 110\n  - cell: \"B\"\n    \
         value: 51\n  - cell: \"#\"\n    value: 128\n  rows:\n{rows}"
    )
}

/// The test map with one NPC slot (the fields the tools read and one stat).
pub(crate) fn fixture_map_with_npc() -> String {
    fixture_map("null").replace(
        "npcs: []\n",
        "npcs:\n- type_id: 30\n  follow_mode: 1\n  position:\n    x: -400\n    y: 0\n    \
         z: -2800\n  rotation:\n    x: 0\n    y: 3072\n    z: 0\n  tracking_range: 1000\n  \
         script_id: 6\n  hp: 500\n  ai_sections:\n  - 0\n  - -1\n  - -1\n  - -1\n  - -1\n  \
         - -1\n  - -1\n  - -1\n  waypoints:\n  - x: 10\n    y: 0\n    z: 0\n",
    )
}

const OBJECTS: &str = "\n  sprites:\n  - {tex_x: 96, tex_y: 40, width: 16, height: 8, position: \
                       {x: 1, y: 2, z: 3}, clut: -1, transparency: 4}\n  instances:\n  - frames:\
                       \n    - {sprite: 0, time: 1}\n    x: 392\n    y: 0\n    flag: 1";

const EXIT_ZERO_TO_ROOM: &str =
    "warps:\n- exit: 0\n  target_exit: 5\n  spawn: {x: 100, y: 0, z: -200}\n";

fn patch_of(text: &str, pack: &str) -> MapPatchText {
    MapPatchText {
        pack: pack.to_owned(),
        base_rights: false,
        file: "mods/patch.yaml".to_owned(),
        text: text.to_owned(),
    }
}

fn patched(map: &str, patches: &[MapPatchText]) -> Result<MapDocument> {
    patch_map_document("testa01", map, patches)
}

fn vec3(x: i32, y: i32, z: i32) -> crate::document::RawVec3 {
    crate::document::RawVec3 { x, y, z }
}

#[test]
fn changes_one_exit_field_by_field_and_leaves_the_others() {
    let map = patched(
        &fixture_map("null"),
        &[patch_of(EXIT_ZERO_TO_ROOM, "mod_a")],
    )
    .unwrap();
    let exit = map.warp(0).unwrap();
    assert_eq!(exit.target_exit, 5);
    assert_eq!(exit.spawn, vec3(100, 0, -200));
    assert_eq!(exit.rotation, 3072);
    assert_eq!(exit.target_map_id.as_deref(), Some("room08"));
    let patch = map.exit_patch(0).unwrap();
    assert_eq!(patch.pack, "mod_a");
    assert!(!patch.base_rights);
    assert!(map.exit_patch(1).is_none());
    assert_eq!(map.warps.len(), 10);
    assert_eq!(map.patches, ["mod_a"]);
}

#[test]
fn patches_apply_bottom_to_top_each_over_the_one_below() {
    let map = patched(
        &fixture_map("null"),
        &[
            patch_of(
                "camera: {projection: 1900}\nlights:\n- {index: 1, color: {r: 9, g: 8, b: 7}}\n\
                 warps:\n- {exit: 2, target_exit: 1}\n",
                "mod_a",
            ),
            patch_of(
                "warps:\n- {exit: 2, target_exit: 4, rotation: 1024}\n",
                "mod_b",
            ),
        ],
    )
    .unwrap();
    assert_eq!(map.camera.projection, 1900);
    assert_eq!(map.camera.viewpoint, vec3(0, -4200, -5900));
    assert_eq!(map.lights[1].color.r, 9);
    assert_eq!(map.lights[1].direction, vec3(1, 1, 1));
    assert_eq!(map.warp(2).unwrap().target_exit, 4);
    assert_eq!(map.warp(2).unwrap().rotation, 1024);
    assert_eq!(map.exit_patch(2).unwrap().pack, "mod_b");
    assert_eq!(map.patched_exits.len(), 1);
    assert_eq!(map.patches, ["mod_a", "mod_b"]);
}

fn empty_grid() -> String {
    let rows: String = (0..100)
        .map(|_| format!("    - \"{}\"\n", ".".repeat(100)))
        .collect();
    format!(
        "collision:\n  grid:\n    width: 100\n    height: 100\n    encoding: legend\n    \
         legend:\n    - {{cell: \".\", value: 0}}\n    rows:\n{rows}"
    )
}

#[test]
fn rectangles_set_every_cell_they_cover() {
    let map = patched(
        &fixture_map("null"),
        &[patch_of(
            "collision:\n  cells:\n  - {column: 40, row: 50, width: 3, height: 2, value: 128}\n\
             \x20 - {column: 41, row: 51, value: 0}\n",
            "mod_a",
        )],
    )
    .unwrap();
    let value = |column, row| map.collision.value(Cell::new(column, row));
    assert_eq!(value(40, 50), 128);
    assert_eq!(value(42, 51), 128);
    assert_eq!(value(41, 51), 0);
    assert_eq!(value(43, 50), 0);
    assert_eq!(value(10, 20), 110);
}

#[test]
fn a_higher_grid_replaces_the_rectangles_below_it_and_its_own_apply_over_it() {
    let map = patched(
        &fixture_map("null"),
        &[
            patch_of(
                "collision:\n  cells:\n  - {column: 40, row: 50, value: 128}\n",
                "mod_a",
            ),
            patch_of(
                &(empty_grid() + "  cells:\n  - {column: 1, row: 2, value: 51}\n"),
                "mod_b",
            ),
        ],
    )
    .unwrap();
    let value = |column, row| map.collision.value(Cell::new(column, row));
    assert_eq!(value(40, 50), 0);
    assert_eq!(value(0, 0), 0);
    assert_eq!(value(10, 20), 0);
    assert_eq!(value(1, 2), 51);
}

#[test]
fn changes_object_sprites_and_instances_by_place() {
    let patches = [patch_of(
        "objects:\n  sprites:\n  - {index: 0, clut: 3}\n  instances:\n  - {index: 0, x: 10, flag: 0}\n",
        "mod_a",
    )];
    let map = patched(&fixture_map(OBJECTS), &patches).unwrap();
    let objects = map.objects.as_ref().expect("the map has objects");
    assert_eq!(objects.sprites[0].clut, 3);
    assert_eq!(objects.sprites[0].tex_x, 96);
    assert_eq!(objects.instances[0].x, 10);
    assert_eq!(objects.instances[0].flag, 0);
    assert_eq!(objects.instances[0].frames.len(), 1);

    let none = patched(&fixture_map("null"), &patches)
        .unwrap_err()
        .to_string();
    assert!(none.contains("no objects"), "{none}");
}

#[test]
fn naming_what_the_data_does_not_have_is_an_error_naming_the_file() {
    let fails = |text: &str, expected: &str| {
        let error = patched(&fixture_map("null"), &[patch_of(text, "mod_a")])
            .unwrap_err()
            .to_string();
        assert!(
            error.starts_with("map 'testa01': patch mods/patch.yaml: "),
            "{error}"
        );
        assert!(error.contains(expected), "{error} lacks {expected}");
    };
    fails(
        "warps:\n- {exit: 12, target_exit: 0}\n",
        "no 'warps' with 'exit' 12",
    );
    fails(
        "npcs:\n- {index: 0, script_id: 3}\n",
        "no 'npcs' with 'index' 0",
    );
    fails(
        "lights:\n- {index: 3, color: {r: 1, g: 1, b: 1}}\n",
        "no 'lights' with 'index' 3",
    );
    fails(
        "warps:\n- {exit: 1, target_exit: 0}\n- {exit: 1, rotation: 0}\n",
        "changed twice",
    );
    fails("warps:\n- {target_exit: 0}\n", "with its 'exit'");
    fails("warps:\n- {exit: 1, rotation: north}\n", "north");
    fails("warps:\n- {exit: 1, sideways: 1}\n", "sideways");
    fails("lights:\n- {index: 0, glow: 1}\n", "glow");
    fails(
        "collision:\n  cells:\n  - {column: 98, row: 0, width: 3, value: 1}\n",
        "leave the",
    );
    fails("music: 3\n", "music");
}

/// An NPC record for `npcs_add`: the slot of [`fixture_map_with_npc`] with another script id.
fn added_npc(script: i32) -> String {
    format!(
        "- type_id: 31\n  follow_mode: 0\n  position: {{x: 200, y: 0, z: 300}}\n  \
         rotation: {{x: 0, y: 0, z: 0}}\n  tracking_range: 0\n  script_id: {script}\n"
    )
}

#[test]
fn npcs_add_puts_whole_npcs_after_the_datas_up_to_eight() {
    let text = format!("npcs_add:\n{}{}", added_npc(40), added_npc(41));
    let map = patched(&fixture_map_with_npc(), &[patch_of(&text, "mod_a")]).unwrap();
    let scripts: Vec<i32> = map.npcs.iter().map(|npc| npc.script_id).collect();
    assert_eq!(scripts, [6, 40, 41]);
    assert_eq!(map.npcs[1].position, vec3(200, 0, 300));

    let too_many = format!("npcs_add:\n{}", (0..8).map(added_npc).collect::<String>());
    let error = patched(&fixture_map_with_npc(), &[patch_of(&too_many, "mod_a")])
        .unwrap_err()
        .to_string();
    assert!(error.contains("9 NPCs; a map holds at most 8"), "{error}");
    assert!(check_map_patch("npcs_add:\n- 3\n").is_err());
}

#[test]
fn a_patch_is_checked_on_its_own_for_what_it_names() {
    assert!(check_map_patch("warps:\n- {exit: 12, target_exit: 0}\n").is_ok());
    assert!(check_map_patch("{}").is_ok());
    assert!(check_map_patch("warps:\n- {exit: -1}\n").is_err());
    assert!(check_map_patch("collision:\n  cells:\n  - {column: 0, row: 0}\n").is_err());
    assert!(check_map_patch("collision:\n  grid: {width: 100}\n").is_err());
    assert!(check_map_patch("camera: {zoom: 2}\n").is_err());
    assert!(check_map_patch("- 1\n").is_err());
    assert!(
        check_map_patch("collision:\n  cells:\n  - {column: 0, row: 0, width: 0, value: 1}\n")
            .unwrap_err()
            .to_string()
            .contains("at least 1 x 1")
    );
}

#[test]
fn a_patch_id_sits_next_to_the_data() {
    assert_eq!(
        map_patch_id("testa01").unwrap().as_str(),
        "map/testa01/patch"
    );
    assert_eq!(
        map_patch_id("example_mod:meadow").unwrap().as_str(),
        "map/example_mod/meadow/patch"
    );
}

/// Packs in a temporary folder, each a pack.yaml and its files.
pub(crate) struct Packs {
    pub(crate) dir: tempfile::TempDir,
}

impl Packs {
    pub(crate) fn new() -> Self {
        Self {
            dir: tempfile::tempdir().unwrap(),
        }
    }

    pub(crate) fn file(&self, path: &str, text: &str) {
        crate::save::write_atomically(&self.dir.path().join(path), text.as_bytes()).unwrap();
    }

    pub(crate) fn pack(&self, id: &str, layer: &str, priority: i32) {
        self.file(
            &format!("{id}/pack.yaml"),
            &format!("id: {id}\nversion: 1.0.0\nlayer: {layer}\npriority: {priority}\n"),
        );
    }

    /// Where a pack is, as the engine's or a mod's.
    pub(crate) fn location(&self, id: &str, origin: PackOrigin) -> PackLocation {
        PackLocation {
            root: self.dir.path().join(id),
            origin,
        }
    }

    /// The packs mounted as the engine's.
    pub(crate) fn mount(&self, ids: &[&str]) -> Vfs {
        let locations: Vec<_> = ids
            .iter()
            .map(|id| self.location(id, PackOrigin::Engine))
            .collect();
        Vfs::mount(&locations).unwrap()
    }
}

pub(crate) fn stacked() -> Packs {
    let packs = Packs::new();
    packs.pack("base", "base", 0);
    packs.file("base/map/testa01/data.yaml", &fixture_map("null"));
    packs.pack("low", "mods", 0);
    packs.file(
        "low/map/testa01/patch.yaml",
        "warps:\n- {exit: 0, target_exit: 7}\n",
    );
    packs.pack("high", "mods", 2);
    packs.file(
        "high/map/testa01/patch.yaml",
        "camera: {projection: 1234}\n",
    );
    packs
}

#[test]
fn load_map_applies_every_patch_over_the_base_bottom_to_top() {
    let packs = stacked();
    let vfs = packs.mount(&["high", "base", "low"]);
    let map = crate::load_map(&vfs, "testa01").unwrap();
    assert_eq!(map.patches, ["low", "high"]);
    assert_eq!(map.warp(0).unwrap().target_exit, 7);
    assert_eq!(map.camera.projection, 1234);
}

#[test]
fn a_packs_whole_data_drops_the_patches_below_it() {
    let packs = stacked();
    packs.pack("mid", "mods", 1);
    packs.file("mid/map/testa01/data.yaml", &fixture_map("null"));
    let vfs = packs.mount(&["base", "low", "mid", "high"]);
    let map = crate::load_map(&vfs, "testa01").unwrap();
    assert_eq!(map.patches, ["high"]);
    assert_eq!(map.warp(0).unwrap().target_exit, 2);
    assert_eq!(map.camera.projection, 1234);
}

#[test]
fn a_patch_that_does_not_apply_stops_the_map_from_loading() {
    let packs = stacked();
    packs.file(
        "high/map/testa01/patch.yaml",
        "npcs:\n- {index: 4, script_id: 1}\n",
    );
    let vfs = packs.mount(&["base", "high"]);
    let error = crate::load_map(&vfs, "testa01").unwrap_err().to_string();
    assert!(error.contains("testa01"), "{error}");
    assert!(error.contains("high"), "{error}");
    // A map without data has no patches that apply.
    assert!(map_patch_sources(&vfs, "testa02").is_empty());
}
