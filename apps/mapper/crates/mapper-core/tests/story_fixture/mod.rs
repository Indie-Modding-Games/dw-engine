//! What the story tests share.

use std::path::Path;

use glam::Vec2;
use mapper_core::testing::{
    DOOR_AND_TOILET, Grid, TableMap, TestContent, TestMap, TestNpc, TestWarp, add_mod_pack, open,
    story_script,
};
use mapper_core::{Action, Mapper};

/// A map whose row 50 has two step cells (51) and one exit cell, with one NPC (talk section 2).
fn area_map() -> TestMap {
    TestMap {
        wide: false,
        warps: vec![TestWarp::to(0, 1, "area_b", 0)],
        npcs: vec![TestNpc {
            position: [100, 0, 100],
            hp: Some(5),
            species: Some("agum"),
        }],
        legend: vec![('A', 51), ('D', 110)],
        grid: Grid::floor().cells(50, 50, "AAD"),
    }
}

/// Script 0: entering map 0 loads script 1 and, until trigger 20, spawns the NPC.
fn map_head() -> String {
    story_script(
        0,
        &[(
            0x0000,
            "at_0010",
            "  story.set_script(1, 0) -- script, map\n  if story.trigger(20) then\n    return ENDED -- end_section\n  end\n\
             \x20 story.load_species_model(3)\n  story.spawn_npc(3, 0, 1) -- species, slot, autotalk\n  return ENDED -- end_section\n",
        )],
    )
}

/// Script 1: the NPC's talk (2), a step cell's guarded line and warp (0x33) and a tune (0xfe).
fn map_script() -> String {
    story_script(
        1,
        &[
            (
                0x0002,
                "at_0020",
                "  story.set_dialog_owner(2)\n  story.show_textbox(\"story_001.text.0001\")\n  return ENDED -- end_section\n",
            ),
            (
                0x0033,
                "at_0040",
                "  if story.trigger(12) then\n    return ENDED -- end_section\n  end\n\
                 \x20 story.show_textbox(\"story_001.text.0002\")\n  if story.var(3) >= 2 then\n\
                 \x20   return story.warp_to(1, 0, 255) -- map, exit, section\n  end\n  return ENDED -- end_section\n",
            ),
            (
                0x00fe,
                "at_0060",
                "  story.set_bgm(1)\n  return ENDED -- end_section\n",
            ),
        ],
    )
}

fn content(root: &Path) -> TestContent {
    let maps = [
        TableMap {
            doors: Some(0),
            toilet: Some(0),
            ..TableMap::plain("area_a", 0, 0)
        },
        TableMap {
            doors: Some(0),
            ..TableMap::plain("area_b", 1, 0)
        },
    ];
    let content = TestContent::new(root, &maps, DOOR_AND_TOILET, &["Plains"]);
    content
        .map("area_a", &area_map())
        .map("area_b", &area_map())
        .file("story/000.lua", &map_head())
        .file("story/001.lua", &map_script())
        .file(
            "text/en/story_001.yaml",
            "text.0001: \"Line one\"\ntext.0002: \"Line two\"\n",
        );
    content
}

pub fn opened(root: &Path) -> Mapper {
    let mut mapper = open(content(root).folders(true));
    mapper.apply(Action::SetCanvasSize(Vec2::new(1000.0, 700.0)));
    mapper.apply(Action::OpenMap("area_a".into()));
    assert!(mapper.messages.is_empty(), "{:?}", mapper.messages);
    mapper
}

/// The map open at script 1's section 0x33.
pub fn at_step_section(root: &Path) -> Mapper {
    let mut mapper = opened(root);
    mapper.apply(Action::OpenSection {
        script: 1,
        section: 0x33,
    });
    mapper
}

pub fn with_target(root: &Path) -> Mapper {
    let mut mapper = opened(root);
    add_mod_pack(&mut mapper, root);
    mapper.messages.clear();
    mapper
}

pub fn code(mapper: &Mapper) -> String {
    dwe_story::write::block_text(mapper.open_code().unwrap())
}
