//! The tools that read maps and the world: the map list, one map, the graph, paths and checks.

use super::*;
use dwe_map::{MapDocument, TriggerBands};
use mapper_core::{Mapper, OpenMap};

pub(super) fn list_maps(server: &mut Server, arguments: &Value) -> Value {
    let filter = arguments
        .get("filter")
        .and_then(Value::as_str)
        .unwrap_or("")
        .to_lowercase();
    server.mapper.refresh_world();
    let maps: Vec<Value> = server
        .mapper
        .world
        .graph
        .nodes
        .iter()
        .filter(|node| {
            filter.is_empty()
                || node.id.contains(&filter)
                || node.area.to_lowercase().contains(&filter)
        })
        .map(|node| {
            json!({"id": node.id, "area": node.area, "area_index": node.area_index, "added": node.added, "title": node.title})
        })
        .collect();
    json!({"count": maps.len(), "maps": maps})
}

pub(super) fn map_info(server: &mut Server, map: &str) -> Result<Value, String> {
    open(server, map)?;
    let mapper = &server.mapper;
    let shown = mapper.map.as_ref().ok_or("no map is open")?;
    let document = &shown.document;
    let area = mapper
        .content
        .as_ref()
        .zip(shown.entry.as_ref())
        .map(|(content, entry)| content.table.display_name(entry).to_owned());
    Ok(json!({
        "id": document.id,
        "area": area,
        "tiles": [document.tiles.width, document.tiles.height],
        "images_from": document.assets_map(),
        "exits": exits_json(shown),
        "npcs": npcs_json(document),
        "events": events_json(mapper),
        "collision": collision_counts(document, &mapper.bands),
        "unsaved": mapper.is_dirty(),
    }))
}

/// The exits in use: where they lead, their trigger cells and where they arrive.
fn exits_json(shown: &OpenMap) -> Vec<Value> {
    shown
        .overlay
        .exits
        .iter()
        .zip(&shown.document.warps)
        .filter(|(mark, _)| mark.is_used())
        .map(|(mark, warp)| {
            json!({
                "exit": mark.exit,
                "to": mark.target.destination().map(|(map, exit)| format!("{map}:{exit}")),
                "cells": mark.cell_count,
                "arrival": {"x": warp.spawn.x, "y": warp.spawn.y, "z": warp.spawn.z, "rotation": warp.rotation},
            })
        })
        .collect()
}

fn npcs_json(document: &MapDocument) -> Vec<Value> {
    document
        .npcs
        .iter()
        .enumerate()
        .map(|(slot, npc)| {
            json!({"slot": slot, "type_id": npc.type_id, "script_id": npc.script_id,
                   "x": npc.position.x, "y": npc.position.y, "z": npc.position.z})
        })
        .collect()
}

/// The story events of the map: their kind, section, cells and where they warp to.
fn events_json(mapper: &Mapper) -> Vec<Value> {
    mapper
        .events()
        .iter()
        .map(|event| {
            let kind = match event.kind {
                EventKind::MapEntry => "map_entry".to_owned(),
                EventKind::MapLoaded => "map_loaded".to_owned(),
                EventKind::Step => "step".to_owned(),
                EventKind::Confirm => "confirm".to_owned(),
                EventKind::Talk { slot } => format!("talk {slot}"),
            };
            let warps: Vec<String> = event
                .jumps
                .iter()
                .filter_map(|jump| Some(format!("{}:{}", jump.to_map.as_ref()?, jump.exit)))
                .collect();
            json!({"kind": kind, "script": event.script, "section": event.section,
                   "cells": event.cells.len(), "exists": event.exists, "warps": warps})
        })
        .collect()
}

/// How many cells of each kind the collision has.
fn collision_counts(document: &MapDocument, bands: &TriggerBands) -> BTreeMap<&'static str, usize> {
    let mut collision = BTreeMap::new();
    for (_, value) in document.collision.cells() {
        let kind = match dwe_map::collision::kind_of(value) {
            CellKind::Free => "free",
            CellKind::Blocked => "wall",
            CellKind::Trigger(value) => match bands.band(value) {
                TriggerBand::Step => "step",
                TriggerBand::Confirm => "confirm",
                TriggerBand::Exit(_) => "exit",
                TriggerBand::Toilet => "toilet",
                TriggerBand::Other => "other",
            },
        };
        *collision.entry(kind).or_default() += 1;
    }
    collision
}

fn edge_json(edge: &WorldEdge) -> Value {
    let mut value = json!({
        "from": edge.from, "to": edge.to, "to_exit": edge.to_exit,
        "two_way": edge.two_way, "label": edge.label(),
    });
    match &edge.kind {
        EdgeKind::Exit { exit } => {
            value["exit"] = json!(exit);
            value["cells"] = json!(edge.cells);
        }
        EdgeKind::Script {
            script,
            section,
            guards,
        } => {
            value["script"] = json!(script);
            value["section"] = json!(section);
            value["guards"] = json!(guards);
        }
    }
    value
}

fn severity(severity: Severity) -> &'static str {
    match severity {
        Severity::Error => "error",
        Severity::Warning => "warning",
        Severity::Info => "note",
    }
}

pub(super) fn world_graph(server: &mut Server, arguments: &Value) -> Value {
    server.mapper.refresh_world();
    let graph = &server.mapper.world.graph;
    let which = arguments
        .get("edges")
        .and_then(Value::as_str)
        .unwrap_or("none");
    let map = arguments.get("map").and_then(Value::as_str);
    let checks: Vec<Value> = graph
        .checks
        .iter()
        .filter(|check| map.is_none_or(|map| check.map == map))
        .filter(|check| map.is_some() || check.severity != Severity::Info)
        .map(|check| json!({"severity": severity(check.severity), "map": check.map, "message": check.message()}))
        .collect();
    let edges: Vec<Value> = graph
        .edges
        .iter()
        .filter(|edge| match map {
            Some(map) => edge.from == map || edge.to == map,
            None => which != "none",
        })
        .filter(|edge| which != "exits" || edge.is_exit())
        .map(edge_json)
        .collect();
    let areas: Vec<Value> = graph
        .areas()
        .into_iter()
        .map(|(index, (name, maps))| json!({"index": index, "name": name, "maps": maps.len()}))
        .collect();
    let count = |severity| {
        graph
            .checks
            .iter()
            .filter(|check| check.severity == severity)
            .count()
    };
    json!({
        "maps": graph.nodes.len(),
        "exits": graph.edges.iter().filter(|edge| edge.is_exit()).count(),
        "script_warps": graph.edges.iter().filter(|edge| !edge.is_exit()).count(),
        "start": graph.start.as_ref().map(|(map, exit)| format!("{map}:{exit}")),
        "errors": count(Severity::Error),
        "warnings": count(Severity::Warning),
        "notes": count(Severity::Info),
        "areas": if map.is_none() { Value::Array(areas) } else { Value::Null },
        "node": map.and_then(|map| graph.node(map)).map(|node| json!({"id": node.id, "area": node.area, "added": node.added, "title": node.title})),
        "checks": checks,
        "edges": edges,
    })
}

pub(super) fn path(server: &mut Server, from: &str, to: &str) -> Result<Value, String> {
    server.mapper.refresh_world();
    let graph = &server.mapper.world.graph;
    for map in [from, to] {
        if graph.node(map).is_none() {
            return Err(format!("there is no map '{map}'"));
        }
    }
    let steps = graph
        .path(from, to)
        .ok_or_else(|| format!("no way leads from {from} to {to}"))?;
    Ok(json!({"steps": steps.into_iter().map(edge_json).collect::<Vec<_>>()}))
}
pub(super) fn validate(server: &mut Server) -> Value {
    server.mapper.refresh_world();
    let graph = &server.mapper.world.graph;
    let checks: Vec<Value> = graph
        .checks
        .iter()
        .filter(|check| check.severity != Severity::Info)
        .map(|check| json!({"severity": severity(check.severity), "map": check.map, "message": check.message()}))
        .collect();
    let broken: Vec<Value> = graph
        .broken
        .iter()
        .map(|(map, why)| json!({"map": map, "error": why}))
        .collect();
    let open = server
        .mapper
        .map
        .as_ref()
        .map(|map| json!({"map": map.document.id, "unsaved": map.is_dirty()}));
    json!({
        "ok": checks.iter().all(|check| check["severity"] != "error") && broken.is_empty(),
        "checks": checks,
        "broken_maps": broken,
        "open_map": open,
    })
}
