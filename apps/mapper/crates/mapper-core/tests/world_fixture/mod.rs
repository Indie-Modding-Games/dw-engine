//! What the world tests share.

use std::path::Path;

use mapper_core::testing::{
    Grid, TableMap, TestContent, TestMap, TestWarp, map_head, open, story_script,
};
use mapper_core::{Mapper, WorldGraph};

/// One exit, arriving at (0, 0, -1050), with trigger cells (on row 50, two per exit) unless
/// told otherwise.
struct Exit {
    warp: TestWarp,
    cells: bool,
}

impl Exit {
    fn to(exit: i32, target_map: i32, target_id: &'static str, target_exit: i32) -> Self {
        Self {
            warp: TestWarp {
                spawn: [0, 0, -1050],
                ..TestWarp::to(exit, target_map, target_id, target_exit)
            },
            cells: true,
        }
    }

    fn unused(exit: i32) -> Self {
        Self {
            warp: TestWarp::unused(exit),
            cells: false,
        }
    }

    fn without_cells(self) -> Self {
        Self {
            cells: false,
            ..self
        }
    }

    fn arriving_at(mut self, z: i32) -> Self {
        self.warp.spawn[2] = z;
        self
    }
}

/// A map with walls on row 0, its exits' cells on row 50 and two step cells (section 51) on row 40.
fn area_map(exits: Vec<Exit>) -> TestMap {
    let mut grid = Grid::floor().walls(0).cells(40, 20, "AA");
    for exit in exits.iter().filter(|exit| exit.cells) {
        let symbol = exit.warp.exit.to_string();
        grid = grid.cells(50, 10 * exit.warp.exit as usize, &symbol.repeat(2));
    }
    let mut legend = vec![('A', 51), ('#', 128)];
    legend.extend((0..10).map(|exit| (char::from(b'0' + exit as u8), 110 + exit)));
    TestMap {
        wide: true,
        warps: exits.into_iter().map(|exit| exit.warp).collect(),
        npcs: Vec::new(),
        legend,
        grid,
    }
}

/// Script 1: stepping on section 51 warps to map 1, exit 0, unless trigger 12 is set.
fn map_script() -> String {
    story_script(
        1,
        &[(
            0x0033,
            "at_0040",
            "  if story.trigger(12) then\n    return ENDED -- end_section\n  end\n\
             \x20 return story.warp_to(1, 0, 255) -- map, exit, section\n",
        )],
    )
}

/// area_a ⇄ area_b (an exit each way and a script warp), area_a's broken exits, area_c → area_d
/// cut off from the start, and area_b's exit 0 arriving in a wall.
fn content(root: &Path) -> TestContent {
    let maps = [
        TableMap::plain("area_a", 0, 0),
        TableMap::plain("area_b", 1, 0),
        TableMap::plain("area_c", 2, 1),
        TableMap::plain("area_d", 3, 1),
        TableMap::plain("ghost", 4, 1),
    ];
    let content = TestContent::new(root, &maps, "", &["Plains", "Woods"]);
    let area_a = vec![
        Exit::to(0, 1, "area_b", 0),
        Exit::to(1, 2, "area_c", 7),
        Exit::to(2, 4, "ghost", 0).without_cells(),
        Exit::to(3, -1, "nowhere_x", 0).without_cells(),
        Exit::unused(4),
    ];
    let area_b = vec![
        Exit::to(0, 0, "area_a", 0).arriving_at(4950),
        Exit::unused(1),
    ];
    content
        .start_at("area_a", 0)
        .map("area_a", &area_map(area_a))
        .map("area_b", &area_map(area_b))
        .map(
            "area_c",
            &area_map(vec![Exit::to(0, 3, "area_d", 0), Exit::unused(1)]),
        )
        .map("area_d", &area_map(vec![Exit::unused(0)]))
        .backgrounds(&["area_a", "area_b", "area_c", "area_d"])
        .file("story/000.lua", &map_head())
        .file("story/001.lua", &map_script());
    content
}

pub fn opened(root: &Path) -> Mapper {
    open(content(root).folders(true))
}

pub fn built(mapper: &mut Mapper) -> WorldGraph {
    mapper.refresh_world();
    mapper.world.graph.clone()
}
