//! What the session tests share.

use std::path::Path;

use dwe_pack::GameFolders;
use glam::Vec2;
use mapper_core::Mapper;
use mapper_core::testing::{
    DOOR_AND_TOILET, Grid, TableMap, TestContent, TestMap, TestNpc, TestWarp, open,
};

/// A map with one exit's trigger cells (value 110) at row 50, columns 50-51, a step trigger (51)
/// next to them and walls on row 0.
pub fn area_map(target: &'static str, target_index: i32) -> TestMap {
    TestMap {
        wide: true,
        warps: vec![
            TestWarp::to(0, target_index, target, 1),
            TestWarp {
                spawn: [400, 0, 200],
                rotation: 1024,
                ..TestWarp::unused(1)
            },
        ],
        npcs: vec![TestNpc {
            position: [100, 0, 100],
            hp: None,
            species: None,
        }],
        legend: vec![('A', 51), ('D', 110), ('#', 128)],
        grid: Grid::floor().walls(0).cells(50, 50, "DDA"),
    }
}

pub fn content(root: &Path) -> GameFolders {
    let maps = [
        TableMap {
            doors: Some(0),
            toilet: Some(0),
            ..TableMap::plain("area_a", 0, 0)
        },
        TableMap::plain("area_b", 1, 1),
        TableMap::plain("area_c", 2, 1),
    ];
    let content = TestContent::new(root, &maps, DOOR_AND_TOILET, &["Plains", "Woods"]);
    content
        .map("area_a", &area_map("area_b", 1))
        .backgrounds(&["area_a"])
        .file("map/area_a/background_night.png", "night")
        .map("area_b", &area_map("area_a", 0));
    // area_c has no data: the browser leaves it out.
    content.folders(false)
}

pub fn opened(root: &Path) -> Mapper {
    let mut mapper = open(content(root));
    mapper.apply(mapper_core::Action::SetCanvasSize(Vec2::new(1000.0, 700.0)));
    mapper
}
