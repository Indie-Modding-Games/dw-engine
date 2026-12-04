//! The maps a mod pack adds to the world graph over a synthetic content folder (neutral ids and
//! numbers): created, connected, renamed and deleted.

use std::path::Path;

use dwe_map::new_map::{Connection, NewMap, Template};
use mapper_core::{Action, Connect, Mapper, Message};

mod world_fixture;
use world_fixture::*;

fn mod_target(mapper: &mut Mapper, root: &Path) {
    mapper.apply(Action::CreateModPack {
        folder: root.join("mods"),
        id: "mine".into(),
    });
    assert!(mapper.current_target().is_some(), "{:?}", mapper.messages);
}

fn errors(mapper: &Mapper) -> Vec<&String> {
    mapper
        .messages
        .iter()
        .filter_map(|message| match message {
            Message::Error(error) => Some(error),
            Message::Info(_) => None,
        })
        .collect()
}

trait WorldEdgeLabel {
    fn label_and_way(&self) -> String;
}

impl WorldEdgeLabel for mapper_core::WorldEdge {
    fn label_and_way(&self) -> String {
        let way = if self.two_way { "two-way" } else { "one-way" };
        format!("{} ({way})", self.label())
    }
}

/// Opens the content with the mod as the target and adds `mine:meadow`, a copy of `area_a`
/// connected to `area_d`'s exit 0.
fn new_meadow(dir: &Path) -> Mapper {
    let mut mapper = opened(dir);
    mod_target(&mut mapper, dir);
    mapper.apply(Action::NewMap(NewMap {
        name: "meadow".into(),
        title: "Prado".into(),
        loading_name: 1,
        template: Template::Copy {
            from: "area_a".into(),
            copy_images: false,
            keep_exits: false,
        },
        connect: Some(Connection {
            map: "area_d".into(),
            exit: 0,
            own_exit: 0,
        }),
    }));
    mapper
}

#[test]
fn a_new_map_is_written_into_the_mod_connected_both_ways_and_opened() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = new_meadow(dir.path());
    assert!(errors(&mapper).is_empty(), "{:?}", mapper.messages);
    let map = mapper.map.as_ref().expect("the new map is open");
    assert_eq!(map.document.id, "mine:meadow");
    let pack = dir.path().join("mods/mine");
    assert!(pack.join("map/mine/meadow/data.yaml").exists());
    assert!(pack.join("map/area_d/patch.yaml").exists());
    assert!(!dir.path().join("content/base/map/mine").exists());

    let graph = built(&mut mapper);
    let node = graph.node("mine:meadow").unwrap();
    assert!(node.added);
    assert_eq!(node.title.as_deref(), Some("Prado"));
    assert_eq!(node.area, "Woods");
    let both: Vec<String> = graph
        .edges
        .iter()
        .filter(|edge| edge.from == "mine:meadow" || edge.to == "mine:meadow")
        .map(WorldEdgeLabel::label_and_way)
        .collect();
    assert_eq!(
        both,
        [
            "area_d:0 → mine:meadow:0 (two-way)",
            "mine:meadow:0 → area_d:0 (two-way)"
        ]
    );
    // area_d's exit 0 had no cells: connecting it gave it a door.
    let way_in = graph
        .edges
        .iter()
        .find(|edge| edge.from == "area_d")
        .unwrap();
    assert_eq!(way_in.cells, 2);
    assert_eq!(mapper.own_maps(), ["mine:meadow"]);
}

#[test]
fn a_map_led_to_is_kept_renamed_with_its_exits_and_deleted_once_free() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = new_meadow(dir.path());
    let pack = dir.path().join("mods/mine");
    // Something leads to it: no delete. A rename takes the mod's exits along.
    mapper.apply(Action::DeleteMap("mine:meadow".into()));
    assert!(
        mapper
            .content
            .as_ref()
            .unwrap()
            .table
            .find("mine:meadow")
            .is_some()
    );
    mapper.messages.clear();
    mapper.apply(Action::RenameMap {
        id: "mine:meadow".into(),
        name: "glade".into(),
    });
    assert!(errors(&mapper).is_empty(), "{:?}", mapper.messages);
    assert_eq!(mapper.map.as_ref().unwrap().document.id, "mine:glade");
    let graph = built(&mut mapper);
    assert!(
        graph
            .edges
            .iter()
            .any(|edge| edge.from == "area_d" && edge.to == "mine:glade")
    );
    // Cut the way in, then the map may go.
    mapper.apply(Action::OpenMap("area_d".into()));
    mapper.apply(Action::Connect(Connect {
        from: "area_d".into(),
        exit: 0,
        to: "area_c".into(),
        to_exit: 0,
        back: false,
    }));
    mapper.apply(Action::Save(dwe_map::save::SaveMode::Patch));
    mapper.messages.clear();
    mapper.apply(Action::DeleteMap("mine:glade".into()));
    assert!(errors(&mapper).is_empty(), "{:?}", mapper.messages);
    assert!(mapper.own_maps().is_empty());
    assert!(!pack.join("map/mine").exists());
}

#[test]
fn only_the_targets_own_maps_may_be_deleted() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    mod_target(&mut mapper, dir.path());
    mapper.apply(Action::DeleteMap("area_d".into()));
    assert_eq!(errors(&mapper).len(), 1);
    assert!(
        dir.path()
            .join("content/base/map/area_d/data.yaml")
            .exists()
    );
}
