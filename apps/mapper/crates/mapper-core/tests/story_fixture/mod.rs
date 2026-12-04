//! What the story tests share.

use dwe_pack::GameFolders;
use glam::Vec2;
use mapper_core::{Action, Mapper};
use std::path::Path;

pub fn write(path: &Path, text: &str) {
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(path, text).unwrap();
}

/// A map whose row 50 has two step cells (51) and one exit cell, with one NPC (talk section 2).
pub fn map_yaml() -> String {
    let mut rows = vec![".".repeat(100); 100];
    rows[50] = format!("{}AAD{}", ".".repeat(50), ".".repeat(47));
    let rows: String = rows.iter().map(|row| format!("  - \"{row}\"\n")).collect();
    format!(
        "camera:\n  viewpoint: {{x: 0, y: -3000, z: -4000}}\n  reference: {{x: 0, y: 0, z: 0}}\n  projection: 1000\n\
         tiles:\n  width: 1\n  height: 1\n  rows: [\"0\"]\n\
         warps:\n\
         - exit: 0\n  spawn: {{x: 0, y: 0, z: -300}}\n  rotation: 0\n  target_map: 1\n  target_map_id: \"area_b\"\n  target_exit: 0\n\
         npcs:\n- type_id: 3\n  follow_mode: 1\n  position: {{x: 100, y: 0, z: 100}}\n  rotation: {{x: 0, y: 0, z: 0}}\n  tracking_range: 300\n  script_id: 2\n  hp: 5\n  waypoints: []\n\
         collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n\
         \x20 - {{cell: \".\", value: 0}}\n  - {{cell: \"A\", value: 51}}\n  - {{cell: \"D\", value: 110}}\n\
         \x20 rows:\n{rows}"
    )
}

pub const MAP_HEAD: &str = "-- dwx lua 3: script 0, from script/dg/000
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER
local PARTNER <const> = story.PARTNER

local routines = {}

-- section 0x0000
function routines.at_0010()
  story.set_script(1, 0) -- script, map
  if story.trigger(20) then
    return ENDED -- end_section
  end
  story.load_species_model(3)
  story.spawn_npc(3, 0, 1) -- species, slot, autotalk
  return ENDED -- end_section
end

return {
  script = 0,
  sections = {
    [0x0000] = routines.at_0010,
  },
}
";

pub const MAP_SCRIPT: &str = "-- dwx lua 3: script 1, from script/dg/001
local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER
local PARTNER <const> = story.PARTNER

local routines = {}

-- section 0x0002
function routines.at_0020()
  story.set_dialog_owner(2)
  story.show_textbox(\"story_001.text.0001\")
  return ENDED -- end_section
end

-- section 0x0033
function routines.at_0040()
  if story.trigger(12) then
    return ENDED -- end_section
  end
  story.show_textbox(\"story_001.text.0002\")
  if story.var(3) >= 2 then
    return story.warp_to(1, 0, 255) -- map, exit, section
  end
  return ENDED -- end_section
end

-- section 0x00fe
function routines.at_0060()
  story.set_bgm(1)
  return ENDED -- end_section
end

return {
  script = 1,
  sections = {
    [0x0002] = routines.at_0020,
    [0x0033] = routines.at_0040,
    [0x00fe] = routines.at_0060,
  },
}
";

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
         - {id: area_b, index: 1, filename: AREA_B, doors: 0, toilet: null, loading_name: 0}\n\
         doors:\n- index: 0\n  doors:\n  - {model_id: 4, position: {x: 200, y: 0, z: 0}, rotation: 0}\n\
         toilets:\n- {index: 0, x1: -200, z1: 0, x2: -300, z2: 100}\n\
         map_names: [' Plains ']\n",
    );
    write(&base.join("map/area_a/data.yaml"), &map_yaml());
    write(&base.join("map/area_b/data.yaml"), &map_yaml());
    write(&base.join("story/000.lua"), MAP_HEAD);
    write(&base.join("story/001.lua"), MAP_SCRIPT);
    write(
        &base.join("text/en/story_001.yaml"),
        "text.0001: \"Line one\"\ntext.0002: \"Line two\"\n",
    );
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
    mapper.apply(Action::SetCanvasSize(Vec2::new(1000.0, 700.0)));
    mapper.apply(Action::OpenMap("area_a".into()));
    assert!(mapper.messages.is_empty(), "{:?}", mapper.messages);
    mapper
}

pub fn with_target(root: &Path) -> Mapper {
    let mut mapper = opened(root);
    mapper.apply(Action::CreateModPack {
        folder: root.join("mods"),
        id: "mine".into(),
    });
    assert!(mapper.current_target().is_some());
    mapper.messages.clear();
    mapper
}

pub fn code(mapper: &Mapper) -> String {
    dwe_story::write::block_text(mapper.open_code().unwrap())
}
