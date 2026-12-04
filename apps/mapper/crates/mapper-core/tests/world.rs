//! The world graph over a synthetic content folder (neutral ids and numbers): its edges, its
//! checks, its layout and paths.

use std::collections::BTreeMap;
use std::path::Path;

use dwe_pack::GameFolders;
use glam::Vec2;
use mapper_core::{Action, CheckKind, Connect, EdgeKind, Mapper, Severity, WorldCheck};

mod world_fixture;
use world_fixture::*;

fn check(severity: Severity, map: &str, kind: CheckKind, exit: Option<i32>) -> WorldCheck {
    WorldCheck {
        severity,
        map: map.to_owned(),
        kind,
        via: exit.map(|exit| EdgeKind::Exit { exit }),
    }
}

#[test]
fn the_graph_has_the_exits_and_script_warps() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    let graph = built(&mut mapper);
    let ids: Vec<&str> = graph.nodes.iter().map(|node| node.id.as_str()).collect();
    assert_eq!(ids, ["area_a", "area_b", "area_c", "area_d"]);
    assert_eq!(graph.node("area_c").unwrap().area, "Woods");
    assert_eq!(graph.start, Some(("area_a".to_owned(), 0)));

    let edges: Vec<(String, bool)> = graph
        .edges
        .iter()
        .map(|edge| (edge.label(), edge.two_way))
        .collect();
    assert_eq!(
        edges,
        [
            ("area_a:0 → area_b:0".to_owned(), true),
            ("area_a 1:51 → area_b:0".to_owned(), true),
            ("area_b:0 → area_a:0".to_owned(), true),
            ("area_c:0 → area_d:0".to_owned(), false),
        ]
    );
    let script = &graph.edges[1];
    assert_eq!(
        script.kind,
        EdgeKind::Script {
            script: 1,
            section: 51,
            guards: "not story.trigger(12)".to_owned()
        }
    );
    assert_eq!(graph.edges[0].cells, 2);

    // Paths and references.
    let path = graph.path("area_b", "area_a").unwrap();
    assert_eq!(path.len(), 1);
    assert!(graph.path("area_a", "area_d").is_none());
    assert_eq!(graph.path("area_a", "area_a").unwrap().len(), 0);
    assert_eq!(graph.references_to("area_b").len(), 2);
}

#[test]
fn the_graph_checks_missing_targets_walls_and_unreachable_maps() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    let graph = built(&mut mapper);
    let missing = |target: &str| CheckKind::MissingMap {
        target: target.to_owned(),
    };
    let expected = [
        check(
            Severity::Error,
            "area_a",
            CheckKind::MissingExit {
                target: "area_c".to_owned(),
                exit: 7,
            },
            Some(1),
        ),
        check(Severity::Error, "area_a", missing("ghost"), Some(2)),
        check(Severity::Error, "area_a", missing("nowhere_x"), Some(3)),
        check(
            Severity::Warning,
            "area_b",
            CheckKind::ArrivalInWall { exit: 0 },
            None,
        ),
        check(Severity::Warning, "area_c", CheckKind::Unreachable, None),
        check(
            Severity::Info,
            "area_c",
            CheckKind::OneWay {
                target: "area_d".to_owned(),
            },
            Some(0),
        ),
        check(Severity::Warning, "area_d", CheckKind::Unreachable, None),
    ];
    let mut checks = graph.checks.clone();
    checks.sort_by(|a, b| (&a.map, &a.kind).cmp(&(&b.map, &b.kind)));
    let mut expected = expected.to_vec();
    expected.sort_by(|a, b| (&a.map, &a.kind).cmp(&(&b.map, &b.kind)));
    assert_eq!(checks, expected);
    assert_eq!(graph.worst("area_a"), Some(Severity::Error));
    assert_eq!(graph.worst("area_c"), Some(Severity::Warning));
    for check in &graph.checks {
        assert!(!check.message().is_empty());
    }
}

#[test]
fn the_layout_is_the_same_every_time_and_keeps_the_maps_the_user_moved() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    let graph = built(&mut mapper);
    let first = graph.layout(&BTreeMap::new());
    assert_eq!(first, graph.layout(&BTreeMap::new()));
    assert_eq!(first.len(), 4);
    for (a, b) in [
        ("area_a", "area_b"),
        ("area_c", "area_d"),
        ("area_a", "area_c"),
    ] {
        assert!(first[a].distance(first[b]) > 10.0, "{a} and {b} overlap");
    }
    // The linked maps of an area sit closer than maps of different areas.
    assert!(first["area_a"].distance(first["area_b"]) < first["area_a"].distance(first["area_d"]));

    mapper.apply(Action::MoveWorldNode {
        id: "area_d".into(),
        to: Vec2::new(5000.0, 5000.0),
    });
    assert_eq!(mapper.world.layout["area_d"], Vec2::new(5000.0, 5000.0));
    let key = mapper.world_key().unwrap();
    assert_eq!(mapper.settings.world_layouts[&key]["area_d"], [5000, 5000]);
    let again = graph.layout(&mapper.pinned());
    assert_eq!(again["area_d"], Vec2::new(5000.0, 5000.0));
    mapper.apply(Action::ResetWorldLayout);
    assert!(mapper.pinned().is_empty());
    assert_eq!(mapper.world.layout, first);
}

#[test]
fn the_open_maps_edits_show_in_the_graph() {
    let dir = tempfile::tempdir().unwrap();
    let mut mapper = opened(dir.path());
    assert!(mapper.refresh_world());
    assert!(!mapper.refresh_world());
    mapper.apply(Action::OpenMap("area_c".into()));
    mapper.apply(Action::Connect(Connect {
        from: "area_c".into(),
        exit: 1,
        to: "area_a".into(),
        to_exit: 4,
        back: false,
    }));
    assert!(mapper.is_dirty());
    let graph = built(&mut mapper);
    let edge = graph
        .edges
        .iter()
        .find(|edge| edge.from == "area_c" && edge.exit() == Some(1))
        .expect("the edited exit is an edge");
    assert_eq!((edge.to.as_str(), edge.to_exit), ("area_a", 4));
}

/// With `DWE_MAPPER_CONTENT` set to a content folder (and the checkout's team packs), the graph of
/// the whole game: every used exit of every map is an edge or a check, the layout places every map
/// and the start map reaches most of the world.
#[test]
fn the_whole_games_graph_classifies_every_exit() {
    let Some(folder) = std::env::var_os("DWE_MAPPER_CONTENT") else {
        eprintln!("DWE_MAPPER_CONTENT is not set: skipped");
        return;
    };
    let team_packs =
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../../packages/content/packs");
    let mut mapper = Mapper::new();
    mapper.apply(Action::OpenContent(GameFolders {
        content: folder.into(),
        team_packs: Some(team_packs),
        mods: Vec::new(),
    }));
    let started = std::time::Instant::now();
    let graph = built(&mut mapper);
    let took = started.elapsed();
    assert!(graph.broken.is_empty(), "{:?}", graph.broken);
    assert!(graph.nodes.len() > 200, "{} maps", graph.nodes.len());
    assert!(graph.start.is_some());
    let content = mapper.content.as_ref().unwrap();
    let mut exits = 0;
    for node in &graph.nodes {
        let document = dwe_map::load_map(content.vfs(), &node.id).unwrap();
        for warp in &document.warps {
            let trigger = u8::try_from(warp.exit)
                .ok()
                .and_then(|exit| mapper.bands.exit_trigger(exit));
            let walkable = document
                .collision
                .cells()
                .any(|(_, value)| Some(value) == trigger);
            let nowhere = dwe_map::warp_target(&content.table, warp)
                == dwe_map::WarpTarget::Nowhere
                && warp.target_map_id.is_none();
            if nowhere || (warp.target_exit < 0 && !walkable) {
                continue;
            }
            exits += 1;
            let edge = graph
                .edges
                .iter()
                .any(|edge| edge.from == node.id && edge.exit() == Some(warp.exit));
            let checked = graph.checks.iter().any(|check| {
                check.map == node.id && check.via == Some(EdgeKind::Exit { exit: warp.exit })
            });
            assert!(edge || checked, "{}:{} is neither", node.id, warp.exit);
        }
    }
    let scripts = graph.edges.iter().filter(|edge| !edge.is_exit()).count();
    assert!(scripts > 0);
    let layout = graph.layout(&BTreeMap::new());
    assert_eq!(layout.len(), graph.nodes.len());
    assert!(layout.values().all(|place| place.is_finite()));
    let start = &graph.start.as_ref().unwrap().0;
    let reached = graph.reachable_from(start).len();
    let count = |severity| {
        graph
            .checks
            .iter()
            .filter(|check| check.severity == severity)
            .count()
    };
    eprintln!(
        "{} maps, {} edges ({exits} used exits, {scripts} script warps), {reached} reached from {start}; \
         checks: {} errors, {} warnings, {} notes; built in {took:?}",
        graph.nodes.len(),
        graph.edges.len(),
        count(Severity::Error),
        count(Severity::Warning),
        count(Severity::Info),
    );
    for check in graph
        .checks
        .iter()
        .filter(|check| check.severity == Severity::Error)
    {
        eprintln!("  {}", check.message());
    }
    assert!(reached * 2 > graph.nodes.len());
}
