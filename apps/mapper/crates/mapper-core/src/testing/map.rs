/// The camera every test map has.
const CAMERA: &str = "camera:\n  viewpoint: {x: 0, y: -3000, z: -4000}\n  reference: {x: 0, y: 0, z: 0}\n  projection: 1000\n";

/// A 100 x 100 collision grid of floor cells.
#[derive(Clone, Debug)]
pub struct Grid {
    rows: Vec<Vec<char>>,
}

impl Grid {
    pub fn floor() -> Self {
        Self {
            rows: vec![vec!['.'; 100]; 100],
        }
    }

    /// A whole row of walls.
    pub fn walls(mut self, row: usize) -> Self {
        self.rows[row] = vec!['#'; 100];
        self
    }

    /// Cells of the legend from a column on.
    pub fn cells(mut self, row: usize, column: usize, cells: &str) -> Self {
        for (offset, cell) in cells.chars().enumerate() {
            self.rows[row][column + offset] = cell;
        }
        self
    }

    fn yaml(&self) -> String {
        self.rows
            .iter()
            .map(|row| format!("  - \"{}\"\n", row.iter().collect::<String>()))
            .collect()
    }
}

/// One exit of a test map.
#[derive(Clone, Debug)]
pub struct TestWarp {
    pub exit: i32,
    pub spawn: [i32; 3],
    pub rotation: i32,
    pub target_map: i32,
    pub target_id: Option<&'static str>,
    pub target_exit: i32,
}

impl TestWarp {
    /// An exit to a map's exit, arriving at (0, 0, -300).
    pub const fn to(exit: i32, target_map: i32, target_id: &'static str, target_exit: i32) -> Self {
        Self {
            exit,
            spawn: [0, 0, -300],
            rotation: 0,
            target_map,
            target_id: Some(target_id),
            target_exit,
        }
    }

    /// An exit that leads nowhere.
    pub const fn unused(exit: i32) -> Self {
        Self {
            exit,
            spawn: [0, 0, -1050],
            rotation: 0,
            target_map: -1,
            target_id: None,
            target_exit: -1,
        }
    }

    fn yaml(&self) -> String {
        let [x, y, z] = self.spawn;
        let target = self
            .target_id
            .map_or("null".to_owned(), |id| format!("\"{id}\""));
        format!(
            "- exit: {}\n  spawn: {{x: {x}, y: {y}, z: {z}}}\n  rotation: {}\n  target_map: {}\n  target_map_id: {target}\n  target_exit: {}\n",
            self.exit, self.rotation, self.target_map, self.target_exit
        )
    }
}

/// An NPC of species 3 whose talk is section 2.
#[derive(Clone, Copy, Debug)]
pub struct TestNpc {
    pub position: [i32; 3],
    pub hp: Option<i32>,
    /// The species' id (`digimon`), which a spawn the mapper writes loads by.
    pub species: Option<&'static str>,
}

impl TestNpc {
    fn yaml(&self) -> String {
        let [x, y, z] = self.position;
        let hp = self.hp.map_or(String::new(), |hp| format!("  hp: {hp}\n"));
        let species = self
            .species
            .map_or(String::new(), |id| format!("  digimon: \"{id}\"\n"));
        format!(
            "- type_id: 3\n  follow_mode: 1\n  position: {{x: {x}, y: {y}, z: {z}}}\n  rotation: {{x: 0, y: 0, z: 0}}\n  tracking_range: 300\n  script_id: 2\n{hp}{species}  waypoints: []\n"
        )
    }
}

/// A map document: the camera every test map has, one tile or a 3 x 2 background, its exits,
/// NPCs, the legend beyond the floor (`.`, 0) and the grid.
#[derive(Clone, Debug)]
pub struct TestMap {
    pub wide: bool,
    pub warps: Vec<TestWarp>,
    pub npcs: Vec<TestNpc>,
    pub legend: Vec<(char, i32)>,
    pub grid: Grid,
}

impl TestMap {
    pub fn yaml(&self) -> String {
        let tiles = if self.wide {
            "  width: 3\n  height: 2\n  rows: [\"0 1 2\", \"3 4 5\"]\n"
        } else {
            "  width: 1\n  height: 1\n  rows: [\"0\"]\n"
        };
        let warps: String = self.warps.iter().map(TestWarp::yaml).collect();
        let npcs = if self.npcs.is_empty() {
            " []\n".to_owned()
        } else {
            format!(
                "\n{}",
                self.npcs.iter().map(TestNpc::yaml).collect::<String>()
            )
        };
        let legend: String = self
            .legend
            .iter()
            .map(|(cell, value)| format!("  - {{cell: \"{cell}\", value: {value}}}\n"))
            .collect();
        format!(
            "{CAMERA}tiles:\n{tiles}warps:\n{warps}npcs:{npcs}\
             collision:\n  width: 100\n  height: 100\n  encoding: \"legend\"\n  legend:\n\
             \x20 - {{cell: \".\", value: 0}}\n{legend}\x20 rows:\n{}",
            self.grid.yaml()
        )
    }
}
