//! The world as a graph (apps/docs/modules/apps/mapper.md, "World"): the maps of the stack, the exits
//! and script warps between them, what is wrong with them, and where to draw each map.
//!
//! The graph is built from the maps as the game loads them (with their patches) and the story as
//! the packs leave it, so an edit shows once it is saved; the map open in the editor takes part as
//! edited. The layout is computed, and the same every time for the same graph: a force layout
//! that starts each area's maps together, with the areas on a grid in the order the start map
//! reaches them. Maps the user moved keep their place (settings, per content folder).

use std::collections::{BTreeMap, BTreeSet, HashMap, VecDeque};

use dwe_map::world;
use dwe_map::{CellKind, MapDocument, MapTable, TriggerBands, WarpTarget, warp_target};
use dwe_pack::{AssetId, Vfs};
use dwe_story::{LoadedScript, MapEvents};
use glam::Vec2;
use serde::Deserialize;

use crate::text;

mod build;
mod layout;

/// Where the field starts: `field/warps`' `start`.
const FIELD_WARPS: &str = "field/warps";
/// How far apart the areas start, in graph units.
const AREA_SPACING: f32 = 520.0;
/// The distance two linked maps settle at.
const LINK_LENGTH: f32 = 90.0;
/// The steps of the force layout.
const LAYOUT_STEPS: usize = 240;

/// How an edge leaves its map.
#[derive(Clone, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub enum EdgeKind {
    /// An exit of the map's table: `exit` of `from`.
    Exit { exit: i32 },
    /// A `warp_to` of a script section that runs on the map, with the conditions on its way.
    Script {
        script: u16,
        section: u16,
        guards: String,
    },
}

/// A way from one map to another: an exit or a script warp, to an exit of the target.
#[derive(Clone, Debug, PartialEq)]
pub struct WorldEdge {
    pub from: String,
    pub to: String,
    pub to_exit: i32,
    pub kind: EdgeKind,
    /// The trigger cells of the exit (0: the player cannot walk into it). Script warps: 0.
    pub cells: usize,
    /// Whether the target has a way back to `from` (an exit or a script warp).
    pub two_way: bool,
}

impl WorldEdge {
    pub fn is_exit(&self) -> bool {
        matches!(self.kind, EdgeKind::Exit { .. })
    }

    /// The exit it leaves through, for an exit.
    pub fn exit(&self) -> Option<i32> {
        match self.kind {
            EdgeKind::Exit { exit } => Some(exit),
            EdgeKind::Script { .. } => None,
        }
    }

    /// `map:exit → map:exit`, or `map script:section → map:exit`.
    pub fn label(&self) -> String {
        match &self.kind {
            EdgeKind::Exit { exit } => {
                format!("{}:{exit} → {}:{}", self.from, self.to, self.to_exit)
            }
            EdgeKind::Script {
                script, section, ..
            } => format!(
                "{} {script}:{section} → {}:{}",
                self.from, self.to, self.to_exit
            ),
        }
    }
}

/// A map of the graph.
#[derive(Clone, Debug, PartialEq)]
pub struct WorldNode {
    pub id: String,
    /// The place name the map is filed under (`loading_name`), its area.
    pub area: String,
    pub area_index: i32,
    /// A pack's own name for a map it added (`text/es/<pack>`), if it has one.
    pub title: Option<String>,
    /// A map a pack added (`pack:name`).
    pub added: bool,
    /// The exits of the document (used or not).
    pub exits: usize,
}

impl WorldNode {
    /// The id and the name shown under it.
    pub fn label(&self) -> String {
        format!(
            "{} · {}",
            self.id,
            self.title.as_deref().unwrap_or(&self.area)
        )
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum Severity {
    Error,
    Warning,
    Info,
}

/// What a check found.
#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub enum CheckKind {
    /// An exit or a warp leads to a map the stack does not have (or whose id and index disagree).
    MissingMap { target: String },
    /// An exit or a warp leads to an exit the target does not have.
    MissingExit { target: String, exit: i32 },
    /// The exit's id names no map, but its original index does: the game goes there anyway.
    Fallback { target: String },
    /// The target has no way back (many are meant: a fall, a one-way door).
    OneWay { target: String },
    /// No way from the start map leads here.
    Unreachable,
    /// The player arrives through this exit inside a wall.
    ArrivalInWall { exit: i32 },
}

/// A problem of the graph, on a map and maybe an edge.
#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct WorldCheck {
    pub severity: Severity,
    pub map: String,
    pub kind: CheckKind,
    /// The edge it is about: an exit, or a script section.
    pub via: Option<EdgeKind>,
}

impl WorldCheck {
    /// The text the errors panel shows.
    pub fn message(&self) -> String {
        let via = match &self.via {
            Some(EdgeKind::Exit { exit }) => format!("{}:{exit}", self.map),
            Some(EdgeKind::Script {
                script, section, ..
            }) => format!("{} ({} {script}:{section})", self.map, text::script_warp()),
            None => self.map.clone(),
        };
        match &self.kind {
            CheckKind::MissingMap { target } => {
                format!("{via}: {} '{target}'", text::check_missing_map())
            }
            CheckKind::MissingExit { target, exit } => {
                format!("{via}: {} {target}:{exit}", text::check_missing_exit())
            }
            CheckKind::Fallback { target } => {
                format!("{via}: {} '{target}'", text::check_fallback())
            }
            CheckKind::OneWay { target } => format!("{via}: {} {target}", text::check_one_way()),
            CheckKind::Unreachable => format!("{via}: {}", text::check_unreachable()),
            CheckKind::ArrivalInWall { exit } => {
                format!("{}:{exit}: {}", self.map, text::check_arrival_in_wall())
            }
        }
    }
}

/// The whole world: maps, the ways between them, the checks and where the field starts.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct WorldGraph {
    pub nodes: Vec<WorldNode>,
    pub edges: Vec<WorldEdge>,
    pub checks: Vec<WorldCheck>,
    /// `field/warps`' start: the map and the exit.
    pub start: Option<(String, i32)>,
    /// Maps of the table whose data does not load, with why.
    pub broken: Vec<(String, String)>,
}

/// The maps a graph is built from: the stack's documents (the editor's as edited) and a way to
/// load a script for the map's events.
pub struct WorldSource<'a> {
    pub vfs: &'a Vfs,
    pub table: &'a MapTable,
    pub bands: &'a TriggerBands,
    /// The map open in the editor, as edited: it replaces the stack's.
    pub open: Option<&'a MapDocument>,
}

#[derive(Deserialize)]
struct FieldWarps {
    start: FieldStart,
}

#[derive(Deserialize)]
struct FieldStart {
    map: String,
    exit: i32,
}

/// `field/warps`' start, if the stack has one.
pub fn field_start(vfs: &Vfs) -> Option<(String, i32)> {
    let text = vfs.read_text(&AssetId::parse(FIELD_WARPS).ok()?).ok()?;
    let warps: FieldWarps = serde_yaml_ng::from_str(&text).ok()?;
    Some((warps.start.map, warps.start.exit))
}

impl WorldGraph {
    pub fn node(&self, id: &str) -> Option<&WorldNode> {
        self.nodes.iter().find(|node| node.id == id)
    }

    /// The maps a walk from `start` reaches through exits with trigger cells and script warps.
    pub fn reachable_from<'a>(&'a self, start: &'a str) -> BTreeSet<&'a str> {
        let mut reached = BTreeSet::new();
        let mut queue = VecDeque::from([start]);
        while let Some(map) = queue.pop_front() {
            if !reached.insert(map) {
                continue;
            }
            for edge in self.edges.iter().filter(|edge| edge.from == map) {
                if edge.cells > 0 || !edge.is_exit() {
                    queue.push_back(edge.to.as_str());
                }
            }
        }
        reached
    }

    /// The shortest way between two maps through any edge: the edges taken, in order. Empty when
    /// `from` is `to`; None when there is no way.
    pub fn path<'a>(&'a self, from: &'a str, to: &'a str) -> Option<Vec<&'a WorldEdge>> {
        let mut came: HashMap<&str, usize> = HashMap::new();
        let mut queue = VecDeque::from([from]);
        let mut seen = BTreeSet::from([from]);
        while let Some(map) = queue.pop_front() {
            if map == to {
                let mut path = Vec::new();
                let mut at = to;
                while let Some(&index) = came.get(at) {
                    path.push(&self.edges[index]);
                    at = self.edges[index].from.as_str();
                }
                path.reverse();
                return Some(path);
            }
            for (index, edge) in self.edges.iter().enumerate() {
                if edge.from == map && seen.insert(edge.to.as_str()) {
                    came.insert(edge.to.as_str(), index);
                    queue.push_back(edge.to.as_str());
                }
            }
        }
        None
    }

    /// The edges of other maps that lead to a map.
    pub fn references_to(&self, id: &str) -> Vec<&WorldEdge> {
        self.edges
            .iter()
            .filter(|edge| edge.to == id && edge.from != id)
            .collect()
    }

    /// The checks about a map, worst first.
    pub fn checks_of(&self, id: &str) -> impl Iterator<Item = &WorldCheck> {
        self.checks.iter().filter(move |check| check.map == id)
    }

    /// The worst severity of a map's checks.
    pub fn worst(&self, id: &str) -> Option<Severity> {
        self.checks_of(id).map(|check| check.severity).min()
    }

    /// The areas of the graph, by their index, with their maps.
    pub fn areas(&self) -> BTreeMap<i32, (String, Vec<&str>)> {
        let mut areas: BTreeMap<i32, (String, Vec<&str>)> = BTreeMap::new();
        for node in &self.nodes {
            areas
                .entry(node.area_index)
                .or_insert_with(|| (node.area.clone(), Vec::new()))
                .1
                .push(&node.id);
        }
        areas
    }
}

/// The maps the game was on this session, in order (no repeats in a row).
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Trail {
    pub maps: Vec<String>,
}

impl Trail {
    pub fn visit(&mut self, map: &str) {
        if self.maps.last().map(String::as_str) != Some(map) {
            self.maps.push(map.to_owned());
        }
    }

    pub fn current(&self) -> Option<&str> {
        self.maps.last().map(String::as_str)
    }

    /// The pairs of maps the game went between.
    pub fn steps(&self) -> impl Iterator<Item = (&str, &str)> {
        self.maps
            .windows(2)
            .map(|pair| (pair[0].as_str(), pair[1].as_str()))
    }
}

/// What the Mundo view shows: the graph, where each map is drawn and the game's trail. The graph
/// is built again when the content, a save or the open map changed since.
#[derive(Clone, Debug, Default)]
pub struct WorldState {
    pub graph: WorldGraph,
    pub layout: BTreeMap<String, Vec2>,
    pub trail: Trail,
    /// The open map the graph was built with, or None when it must be built again.
    pub(crate) built_with: Option<Option<MapDocument>>,
}

impl WorldState {
    /// Builds the graph again on the next look.
    pub fn invalidate(&mut self) {
        self.built_with = None;
    }
}
