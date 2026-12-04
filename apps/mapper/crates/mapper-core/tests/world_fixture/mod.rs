//! What the world tests share.

use std::path::Path;

use dwe_pack::GameFolders;
use mapper_core::{Action, Mapper, WorldGraph};

pub fn write(path: &Path, text: &str) {
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(path, text).unwrap();
}

/// One exit: its number, where the player arrives through it (original z), the target's index and
/// id, the target's exit, and whether it has trigger cells (on row 50, two per exit).
pub struct Exit {
    exit: i32,
    arrival_z: i32,
    target_map: i32,
    target_id: Option<&'static str>,
    target_exit: i32,
    cells: bool,
}

pub const fn exit(exit: i32, target_map: i32, target_id: &'static str, target_exit: i32) -> Exit {
    Exit {
        exit,
        arrival_z: -1050,
        target_map,
        target_id: Some(target_id),
        target_exit,
        cells: true,
    }
}

pub const fn unused(exit: i32) -> Exit {
    Exit {
        exit,
        arrival_z: -1050,
        target_map: -1,
        target_id: None,
        target_exit: -1,
        cells: false,
    }
}

/// A map with walls on row 0, its exits' cells on row 50 and two step cells (section 51) on row 40.
pub fn map_yaml(exits: &[Exit]) -> String {
    let mut rows: Vec<Vec<char>> = vec![vec!['.'; 100]; 100];
    rows[0] = vec!['#'; 100];
    rows[40][20] = 'A';
    rows[40][21] = 'A';
    let mut warps = String::new();
    for exit in exits {
        if exit.cells {
            let symbol = char::from(b'0' + exit.exit as u8);
            rows[50][10 * exit.exit as usize] = symbol;
            rows[50][10 * exit.exit as usize + 1] = symbol;
        }
        let target = exit
            .target_id
            .map_or("null".to_owned(), |id| format!("\"{id}\""));
        warps += &format!(
            "- exit: {}\n  spawn: {{x: 0, y: 0, z: {}}}\n  rotation: 0\n  target_map: {}\n  target_map_id: {target}\n  target_exit: {}\n",
            exit.exit, exit.arrival_z, exit.target_map, exit.target_exit
        );
    }
    let rows: String = rows
        .iter()
        .map(|row| format!("  - \"{}\"\n", row.iter().collect::<String>()))
        .collect();
    let legend: String = (0..10)
        .map(|exit| format!("  - {{cell: \"{exit}\", value: {}}}\n", 110 + exit))
        .collect();
    format!(
        "camera:\n  viewpoint: {{x: 0, y: -3000, z: -4000}}\n  reference: {{x: 0, y: 0, z: 0}}\n  projection: 1000\n\
         tiles:\n  width: 3\n  height: 2\n  rows: [\"0 1 2\", \"3 4 5\"]\n\
         warps:\n{warps}\
         npcs: []\n\
         collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n\
         \x20 - {{cell: \".\", value: 0}}\n  - {{cell: \"A\", value: 51}}\n  - {{cell: \"#\", value: 128}}\n{legend}\
         \x20 rows:\n{rows}"
    )
}

/// MAPHEAD: entering map 0 loads script 1.
pub const MAP_HEAD: &str = "-- dwx lua 3: script 0, from script/dg/000
local story <const> = story
local ENDED <const> = story.ENDED

local routines = {}

-- section 0x0000
function routines.at_0010()
  story.set_script(1, 0) -- script, map
  return ENDED -- end_section
end

return {
  script = 0,
  sections = {
    [0x0000] = routines.at_0010,
  },
}
";

/// Script 1: stepping on section 51 warps to map 1, exit 0, unless trigger 12 is set.
pub const MAP_SCRIPT: &str = "-- dwx lua 3: script 1, from script/dg/001
local story <const> = story
local ENDED <const> = story.ENDED

local routines = {}

-- section 0x0033
function routines.at_0040()
  if story.trigger(12) then
    return ENDED -- end_section
  end
  return story.warp_to(1, 0, 255) -- map, exit, section
end

return {
  script = 1,
  sections = {
    [0x0033] = routines.at_0040,
  },
}
";

/// area_a ⇄ area_b (an exit each way and a script warp), area_a's broken exits, area_c → area_d
/// cut off from the start, and area_b's exit 0 arriving in a wall.
pub fn content(root: &Path) -> GameFolders {
    let base = root.join("content/base");
    write(
        &base.join("pack.yaml"),
        "id: base\nversion: 1.0.0\nlayer: base\n",
    );
    write(
        &base.join("data/maps.yaml"),
        "maps:\n\
         - {id: area_a, index: 0, filename: AREA_A, doors: null, toilet: null, loading_name: 0}\n\
         - {id: area_b, index: 1, filename: AREA_B, doors: null, toilet: null, loading_name: 0}\n\
         - {id: area_c, index: 2, filename: AREA_C, doors: null, toilet: null, loading_name: 1}\n\
         - {id: area_d, index: 3, filename: AREA_D, doors: null, toilet: null, loading_name: 1}\n\
         - {id: ghost, index: 4, filename: GHOST, doors: null, toilet: null, loading_name: 1}\n\
         map_names: [' Plains ', ' Woods ']\n",
    );
    write(
        &base.join("field/warps.yaml"),
        "start:\n  map: area_a\n  exit: 0\n",
    );
    write(
        &base.join("map/area_a/data.yaml"),
        &map_yaml(&[
            exit(0, 1, "area_b", 0),
            exit(1, 2, "area_c", 7),
            Exit {
                cells: false,
                ..exit(2, 4, "ghost", 0)
            },
            Exit {
                cells: false,
                ..exit(3, -1, "nowhere_x", 0)
            },
            unused(4),
        ]),
    );
    write(
        &base.join("map/area_b/data.yaml"),
        &map_yaml(&[
            Exit {
                arrival_z: 4950,
                ..exit(0, 0, "area_a", 0)
            },
            unused(1),
        ]),
    );
    write(
        &base.join("map/area_c/data.yaml"),
        &map_yaml(&[exit(0, 3, "area_d", 0), unused(1)]),
    );
    write(&base.join("map/area_d/data.yaml"), &map_yaml(&[unused(0)]));
    for map in ["area_a", "area_b", "area_c", "area_d"] {
        write(&base.join(format!("map/{map}/background_day.png")), "day");
    }
    write(&base.join("story/000.lua"), MAP_HEAD);
    write(&base.join("story/001.lua"), MAP_SCRIPT);
    GameFolders {
        content: root.join("content"),
        mods: vec![root.join("mods")],
        ..GameFolders::default()
    }
}

pub fn opened(root: &Path) -> Mapper {
    std::fs::create_dir_all(root.join("mods")).unwrap();
    let mut mapper = Mapper::new();
    mapper.apply(Action::OpenContent(content(root)));
    assert!(mapper.messages.is_empty(), "{:?}", mapper.messages);
    mapper
}

pub fn built(mapper: &mut Mapper) -> WorldGraph {
    mapper.refresh_world();
    mapper.world.graph.clone()
}
