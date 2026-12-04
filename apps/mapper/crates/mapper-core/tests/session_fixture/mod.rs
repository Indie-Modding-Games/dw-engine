//! What the session tests share.

use std::path::Path;

use dwe_pack::GameFolders;
use glam::Vec2;
use mapper_core::{Action, Mapper};

/// A map document with one exit's trigger cells (value 110) at row 50, columns 50-51, a step
/// trigger (51) next to them and walls on row 0.
pub fn map_yaml(target: &str, target_index: i32) -> String {
    let mut rows = vec![".".repeat(100); 100];
    rows[0] = "#".repeat(100);
    rows[50] = format!("{}DDA{}", ".".repeat(50), ".".repeat(47));
    let rows: String = rows.iter().map(|row| format!("  - \"{row}\"\n")).collect();
    format!(
        "camera:\n  viewpoint: {{x: 0, y: -3000, z: -4000}}\n  reference: {{x: 0, y: 0, z: 0}}\n  projection: 1000\n\
         tiles:\n  width: 3\n  height: 2\n  rows: [\"0 1 2\", \"3 4 5\"]\n\
         warps:\n\
         - exit: 0\n  spawn: {{x: 0, y: 0, z: -300}}\n  rotation: 0\n  target_map: {target_index}\n  target_map_id: \"{target}\"\n  target_exit: 1\n\
         - exit: 1\n  spawn: {{x: 400, y: 0, z: 200}}\n  rotation: 1024\n  target_map: -1\n  target_map_id: null\n  target_exit: -1\n\
         npcs:\n- type_id: 3\n  follow_mode: 1\n  position: {{x: 100, y: 0, z: 100}}\n  rotation: {{x: 0, y: 0, z: 0}}\n  tracking_range: 300\n  script_id: 2\n  waypoints: []\n\
         collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n\
         \x20 - {{cell: \".\", value: 0}}\n  - {{cell: \"A\", value: 51}}\n  - {{cell: \"D\", value: 110}}\n  - {{cell: \"#\", value: 128}}\n\
         \x20 rows:\n{rows}"
    )
}

pub fn write(path: &Path, text: &str) {
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(path, text).unwrap();
}

pub fn content(root: &Path) -> GameFolders {
    let base = root.join("content/base");
    write(
        &base.join("pack.yaml"),
        "id: base\nversion: 1.0.0\nlayer: base\n",
    );
    write(
        &base.join("data/maps.yaml"),
        "maps:\n\
         - {id: area_a, index: 0, filename: AREA_A, doors: 0, toilet: 0, loading_name: 0}\n\
         - {id: area_b, index: 1, filename: AREA_B, doors: null, toilet: null, loading_name: 1}\n\
         - {id: area_c, index: 2, filename: AREA_C, doors: null, toilet: null, loading_name: 1}\n\
         doors:\n- index: 0\n  doors:\n  - {model_id: 4, position: {x: 200, y: 0, z: 0}, rotation: 0}\n\
         toilets:\n- {index: 0, x1: -200, z1: 0, x2: -300, z2: 100}\n\
         map_names: [' Plains ', ' Woods ']\n",
    );
    write(&base.join("map/area_a/data.yaml"), &map_yaml("area_b", 1));
    write(&base.join("map/area_a/background_day.png"), "day");
    write(&base.join("map/area_a/background_night.png"), "night");
    write(&base.join("map/area_b/data.yaml"), &map_yaml("area_a", 0));
    // area_c has no data: the browser leaves it out.
    GameFolders {
        content: root.join("content"),
        ..GameFolders::default()
    }
}

pub fn opened(root: &Path) -> Mapper {
    let mut mapper = Mapper::new();
    mapper.apply(Action::OpenContent(content(root)));
    assert!(mapper.messages.is_empty(), "{:?}", mapper.messages);
    mapper.apply(Action::SetCanvasSize(Vec2::new(1000.0, 700.0)));
    mapper
}
