use super::*;
use crate::world::Cell;

/// A small synthetic map document: neutral numbers, the layout `dwx` writes.
pub(crate) fn sample_yaml() -> String {
    let mut rows = vec!["#".repeat(100); 100];
    rows[50] = format!(
        "{}{}{}",
        "#".repeat(40),
        ".".repeat(10) + "DD",
        "#".repeat(48)
    );
    rows[51] = format!(
        "{}{}{}",
        "#".repeat(40),
        "AAB".to_owned() + &".".repeat(9),
        "#".repeat(48)
    );
    let rows: String = rows.iter().map(|row| format!("  - \"{row}\"\n")).collect();
    format!(
        "camera:\n  viewpoint: {{x: 0, y: -3000, z: -4000}}\n  reference: {{x: 0, y: 0, z: 0}}\n  projection: 1000\n\
         lights: []\nambient: {{r: 0, g: 0, b: 0}}\n\
         tiles:\n  width: 3\n  height: 2\n  rows:\n  - \"0 1 2\"\n  - \"3 4 -1\"\n\
         objects: null\n\
         warps:\n\
         - exit: 0\n  spawn: {{x: 100, y: 0, z: -200}}\n  rotation: 1024\n  target_map: 5\n  target_map_id: \"area_b\"\n  target_exit: 1\n\
         - exit: 1\n  spawn: {{x: 0, y: 0, z: 0}}\n  rotation: 0\n  target_map: -1\n  target_map_id: null\n  target_exit: -1\n\
         npcs:\n\
         - type_id: 7\n  follow_mode: 1\n  position: {{x: -300, y: 0, z: 400}}\n  rotation: {{x: 0, y: 2048, z: 0}}\n  tracking_range: 500\n  script_id: 3\n  hp: 1\n  waypoints:\n  - {{x: 10, y: 0, z: 20}}\n\
         collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n\
         \x20 - cell: \".\"\n    value: 0\n  - cell: \"A\"\n    value: 51\n  - cell: \"B\"\n    value: 80\n\
         \x20 - cell: \"D\"\n    value: 110\n  - cell: \"#\"\n    value: 128\n  rows:\n{rows}"
    )
}

#[test]
fn reads_the_parts_the_tools_show() {
    let map = MapDocument::parse("area_a", &sample_yaml()).unwrap();
    assert_eq!(map.tiles.width, 3);
    assert_eq!(map.warps.len(), 2);
    assert_eq!(
        map.warp(0).unwrap().target_map_id.as_deref(),
        Some("area_b")
    );
    assert_eq!(map.npcs[0].waypoints.len(), 1);
    assert_eq!(map.collision.value(Cell::new(50, 50)), 110);
    assert_eq!(map.collision.value(Cell::new(40, 51)), 51);
    assert_eq!(map.camera_desc().focal_length, 1000.0);
    assert!(MapDocument::parse("area_a", "camera: 1\n").is_err());
}

#[test]
fn path_pairs_parts_with_waypoints_until_the_end() {
    let point = |x| RawVec3 { x, y: 0, z: 0 };
    let npc = |ai_sections: Vec<i32>, waypoints: Vec<RawVec3>| Npc {
        type_id: 0,
        follow_mode: 0,
        position: RawVec3::default(),
        rotation: RawVec3::default(),
        tracking_range: 0,
        script_id: 0,
        ai_sections,
        waypoints,
        other: Mapping::new(),
    };
    let walker = npc(
        vec![1, 0, 2, -1, 1],
        vec![point(5), point(30), point(-7), point(9)],
    );
    assert_eq!(
        walker.path(),
        [
            PathPart::Walk(point(5)),
            PathPart::Wait(30),
            PathPart::Run(point(-7))
        ]
    );
    // Fewer waypoints than parts: the missing ones read zeros.
    let short = npc(vec![0, 1], vec![point(12)]);
    assert_eq!(short.path(), [PathPart::Wait(12), PathPart::Walk(point(0))]);
    // An unknown part stops the path.
    assert_eq!(
        npc(vec![1, 9, 1], vec![point(1); 3]).path(),
        [PathPart::Walk(point(1))]
    );
    assert!(npc(vec![], vec![point(1)]).path().is_empty());
}

fn tree(text: &str) -> Value {
    serde_yaml_ng::from_str(text).unwrap()
}

#[test]
fn writes_back_what_it_read_with_the_keys_it_skips() {
    let text = sample_yaml();
    let map = MapDocument::parse("area_a", &text).unwrap();
    assert_eq!(map.npcs[0].other.get("hp"), Some(&Value::from(1)));
    let written = map.to_yaml();
    assert_eq!(tree(&written), tree(&text));
    // Written as dwx writes: block style, so a second pass gives the same text.
    let again = MapDocument::parse("area_a", &written).unwrap();
    assert_eq!(again.to_yaml(), written);
    assert_eq!(
        again,
        MapDocument {
            source: again.source.clone(),
            ..map
        }
    );
}

#[test]
fn edits_land_in_place_and_keep_the_rest() {
    let mut map = MapDocument::parse("area_a", &sample_yaml()).unwrap();
    map.warps[1].target_map_id = Some("area_c".to_owned());
    map.npcs[0].position.x = 55;
    map.npcs[0].waypoints.clear();
    map.npcs[0].ai_sections = vec![1, -1];
    map.npcs[0].other.insert(Value::from("hp"), Value::from(9));
    map.collision.set(Cell::new(1, 1), 51);
    let back = MapDocument::parse("area_a", &map.to_yaml()).unwrap();
    assert_eq!(back.warps[1].target_map_id.as_deref(), Some("area_c"));
    assert_eq!(back.npcs[0].position.x, 55);
    assert!(back.npcs[0].waypoints.is_empty());
    assert_eq!(back.npcs[0].ai_sections, [1, -1]);
    assert_eq!(back.npcs[0].other.get("hp"), Some(&Value::from(9)));
    assert_eq!(back.collision.value(Cell::new(1, 1)), 51);
    let written = tree(&map.to_yaml());
    let keys: Vec<_> = written["npcs"][0]
        .as_mapping()
        .unwrap()
        .keys()
        .filter_map(Value::as_str)
        .collect();
    assert_eq!(
        keys,
        [
            "type_id",
            "follow_mode",
            "position",
            "rotation",
            "tracking_range",
            "script_id",
            "hp",
            "waypoints",
            "ai_sections"
        ]
    );
    assert_eq!(written["ambient"], tree("{r: 0, g: 0, b: 0}"));
}

#[test]
fn a_new_slot_writes_its_empty_path() {
    let mut map = MapDocument::parse("area_a", &sample_yaml()).unwrap();
    let mut npc = map.npcs[0].clone();
    npc.waypoints.clear();
    map.npcs.push(npc);
    let written = tree(&map.to_yaml());
    let added = written["npcs"][map.npcs.len() - 1].as_mapping().unwrap();
    assert_eq!(added.get("waypoints"), Some(&Value::Sequence(Vec::new())));
    assert!(added.contains_key("ai_sections"));
}
