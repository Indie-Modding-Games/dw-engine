use std::path::{Path, PathBuf};

use dwe_pack::GameFolders;

use super::TestMap;
use crate::{Action, Mapper};

pub fn write(path: &Path, text: &str) {
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    std::fs::write(path, text).unwrap();
}

/// The doors and the toilet of map index 0, after the maps of `data/maps`.
pub const DOOR_AND_TOILET: &str = "doors:\n- index: 0\n  doors:\n  - {model_id: 4, position: {x: 200, y: 0, z: 0}, rotation: 0}\n\
     toilets:\n- {index: 0, x1: -200, z1: 0, x2: -300, z2: 100}\n";

/// A map of `data/maps`.
#[derive(Clone, Copy, Debug)]
pub struct TableMap {
    pub id: &'static str,
    pub index: i32,
    pub doors: Option<i32>,
    pub toilet: Option<i32>,
    pub loading_name: i32,
}

impl TableMap {
    /// A map without doors or toilet.
    pub const fn plain(id: &'static str, index: i32, loading_name: i32) -> Self {
        Self {
            id,
            index,
            doors: None,
            toilet: None,
            loading_name,
        }
    }

    fn yaml(&self) -> String {
        let number =
            |value: Option<i32>| value.map_or("null".to_owned(), |value| value.to_string());
        format!(
            "- {{id: {}, index: {}, filename: {}, doors: {}, toilet: {}, loading_name: {}}}\n",
            self.id,
            self.index,
            self.id.to_uppercase(),
            number(self.doors),
            number(self.toilet),
            self.loading_name
        )
    }
}

/// A content folder with its base pack, under a test's temporary folder.
pub struct TestContent {
    root: PathBuf,
    base: PathBuf,
}

impl TestContent {
    /// The base pack with its map table: the maps, what follows them (doors, toilets) and the
    /// place names.
    pub fn new(root: &Path, maps: &[TableMap], after_maps: &str, names: &[&str]) -> Self {
        let base = root.join("content/base");
        write(
            &base.join("pack.yaml"),
            "id: base\nversion: 1.0.0\nlayer: base\n",
        );
        let maps: String = maps.iter().map(TableMap::yaml).collect();
        let names: Vec<String> = names.iter().map(|name| format!("' {name} '")).collect();
        write(
            &base.join("data/maps.yaml"),
            &format!(
                "maps:\n{maps}{after_maps}map_names: [{}]\n",
                names.join(", ")
            ),
        );
        Self {
            root: root.to_owned(),
            base,
        }
    }

    /// A file of the base pack.
    pub fn file(&self, path: &str, text: &str) -> &Self {
        write(&self.base.join(path), text);
        self
    }

    pub fn map(&self, id: &str, map: &TestMap) -> &Self {
        self.file(&format!("map/{id}/data.yaml"), &map.yaml())
    }

    pub fn backgrounds(&self, maps: &[&str]) -> &Self {
        for map in maps {
            self.file(&format!("map/{map}/background_day.png"), "day");
        }
        self
    }

    /// Where a new game starts.
    pub fn start_at(&self, map: &str, exit: i32) -> &Self {
        self.file(
            "field/warps.yaml",
            &format!("start:\n  map: {map}\n  exit: {exit}\n"),
        )
    }

    /// The folders the editor opens; with `mods`, an empty mods folder too.
    pub fn folders(&self, mods: bool) -> GameFolders {
        let mut folders = GameFolders {
            content: self.root.join("content"),
            ..GameFolders::default()
        };
        if mods {
            std::fs::create_dir_all(self.root.join("mods")).unwrap();
            folders.mods = vec![self.root.join("mods")];
        }
        folders
    }
}

/// The editor with the folders open and nothing said.
pub fn open(folders: GameFolders) -> Mapper {
    let mut mapper = Mapper::new();
    mapper.apply(Action::OpenContent(folders));
    assert!(mapper.messages.is_empty(), "{:?}", mapper.messages);
    mapper
}

/// A new mod pack `mine` in the mods folder as the target.
pub fn add_mod_pack(mapper: &mut Mapper, root: &Path) {
    mapper.apply(Action::CreateModPack {
        folder: root.join("mods"),
        id: "mine".into(),
    });
    assert!(mapper.current_target().is_some(), "{:?}", mapper.messages);
}
