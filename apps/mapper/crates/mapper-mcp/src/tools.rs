//! The server's tools: what each one takes (a JSON schema) and does. Reads look at the content as
//! the editor shows it; edits go through the editor's actions on the map they name and stay
//! unsaved until `save`, or are undone at once with `dry_run`; live tools talk to a linked game.

use std::collections::BTreeMap;

use dwe_map::new_map::{self, Connection, NewMap, Template};
use dwe_map::save::SaveMode;
use dwe_map::world::Cell;
use dwe_map::{CellKind, TriggerBand};
use dwe_pack::AssetId;
use dwe_story::describe::Names;
use dwe_story::edit::StmtPath;
use dwe_story::{Block, EventKind, StmtKind};
use mapper_core::{Action, Connect, EdgeKind, Severity, StoryEdit, WorldEdge};
use serde_json::{Value, json};

use crate::{Server, errors};

mod edits;
mod live;
mod maps;
mod schemas;
mod story;

pub const INSTRUCTIONS: &str = "Map editor of dwe. Read maps, the world graph and story sections; \
edit exits, collision, NPCs, story sections and lines (every edit takes dry_run: true to see the \
patch without keeping it); `save` writes the open map's edits into the target pack; `new_map` \
adds a map to the target pack. Edits are kept on one open map at a time: save or discard before \
editing another. Live tools need a running game (live_connect).";

/// The most results `find` gives.
const MOST_FOUND: usize = 200;

fn object(properties: Value, required: &[&str]) -> Value {
    json!({
        "type": "object",
        "properties": properties,
        "required": required,
        "additionalProperties": false,
    })
}

fn dry_run() -> Value {
    json!({"type": "boolean", "description": "Answer with the patch the edit gives, without keeping it.", "default": false})
}

/// Every tool: its name, what it does and the schema of its arguments.
pub fn list() -> Vec<Value> {
    [
        schemas::read(),
        schemas::map_edits(),
        schemas::story_edits(),
        schemas::live(),
    ]
    .into_iter()
    .flatten()
    .map(|(name, description, schema)| {
        json!({"name": name, "description": description, "inputSchema": schema})
    })
    .collect()
}

pub fn exists(name: &str) -> bool {
    list()
        .iter()
        .any(|tool| tool.get("name").and_then(Value::as_str) == Some(name))
}

fn string<'a>(arguments: &'a Value, key: &str) -> Result<&'a str, String> {
    arguments
        .get(key)
        .and_then(Value::as_str)
        .ok_or_else(|| format!("'{key}' is needed (a string)"))
}

fn integer(arguments: &Value, key: &str) -> Result<i64, String> {
    arguments
        .get(key)
        .and_then(Value::as_i64)
        .ok_or_else(|| format!("'{key}' is needed (an integer)"))
}

fn small<T: TryFrom<i64>>(arguments: &Value, key: &str) -> Result<T, String> {
    let value = integer(arguments, key)?;
    T::try_from(value).map_err(|_| format!("'{key}' is out of range: {value}"))
}

fn flag(arguments: &Value, key: &str) -> bool {
    arguments.get(key).and_then(Value::as_bool).unwrap_or(false)
}

pub fn call(server: &mut Server, name: &str, arguments: &Value) -> Result<Value, String> {
    match name {
        "list_maps" => Ok(maps::list_maps(server, arguments)),
        "map_info" => maps::map_info(server, string(arguments, "map")?),
        "world_graph" => Ok(maps::world_graph(server, arguments)),
        "path" => maps::path(server, string(arguments, "from")?, string(arguments, "to")?),
        "section" => story::section(server, arguments),
        "find" => story::find(server, string(arguments, "query")?),
        "validate" => Ok(maps::validate(server)),
        "set_exit" => edits::set_exit(server, arguments),
        "set_collision_rect" => {
            let cell = |column, row| -> Result<Cell, String> {
                Ok(Cell::new(small(arguments, column)?, small(arguments, row)?))
            };
            let from = cell("column0", "row0")?;
            let to = cell("column1", "row1")?;
            let value = small(arguments, "value")?;
            edits::edit_map(
                server,
                arguments,
                vec![Action::PaintRect { from, to, value }],
            )
        }
        "add_npc" => edits::add_npc(server, arguments),
        "move_npc" => {
            open(server, string(arguments, "map")?)?;
            let slot: usize = small(arguments, "slot")?;
            let npc = edits::moved_npc(server, slot, arguments)?;
            edits::edit_map(server, arguments, vec![Action::SetNpc { slot, npc }])
        }
        "edit_section" => edits::edit_section(server, arguments),
        "set_text" => {
            let key = string(arguments, "key")?.to_owned();
            let text = string(arguments, "text")?.to_owned();
            edits::edit_map(server, arguments, vec![Action::SetText { key, text }])
        }
        "new_map" => edits::new_map(server, arguments),
        "save" => edits::save(server, flag(arguments, "whole")),
        "discard" => {
            server.mapper.apply(Action::Revert);
            Ok(json!({"discarded": true}))
        }
        "live_connect" => {
            server.connect(string(arguments, "endpoint")?)?;
            live::live_status(server)
        }
        "live_status" => live::live_status(server),
        "live_reload" => {
            let exit = arguments
                .get("exit")
                .and_then(Value::as_i64)
                .and_then(|exit| i32::try_from(exit).ok());
            let reloaded = live::live(server)?
                .reload_map(exit)
                .map_err(|error| error.to_string())?;
            Ok(json!({"map": reloaded.map, "exit": reloaded.exit}))
        }
        "probar_evento" => live::probar_evento(server, arguments),
        "play_from" => live::play_from(server, arguments),
        other => Err(format!("unknown tool '{other}'")),
    }
}

/// Opens a map, unless another one has unsaved edits.
fn open(server: &mut Server, map: &str) -> Result<(), String> {
    let mapper = &mut server.mapper;
    if let Some(shown) = &mapper.map {
        if shown.document.id == map {
            return Ok(());
        }
        if mapper.is_dirty() {
            return Err(format!(
                "the map '{}' has unsaved edits: save or discard them first",
                shown.document.id
            ));
        }
    }
    mapper.apply(Action::OpenMap(map.to_owned()));
    if mapper
        .map
        .as_ref()
        .is_none_or(|shown| shown.document.id != map)
    {
        let problems = errors(mapper);
        return Err(format!(
            "the map '{map}' does not open: {}",
            problems.join("; ")
        ));
    }
    Ok(())
}
