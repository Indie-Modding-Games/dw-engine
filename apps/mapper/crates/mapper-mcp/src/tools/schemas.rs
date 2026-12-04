//! The schema of each tool's arguments, in the order `tools/list` gives them.

use serde_json::{Value, json};

use super::{dry_run, object};

/// A tool: its name, what it does and the schema of its arguments.
pub(super) type Schema = (&'static str, &'static str, Value);

/// The tools that read: maps, the world, story sections and checks.
pub(super) fn read() -> Vec<Schema> {
    let map = map_id();
    vec![
        (
            "list_maps",
            "The maps of the content with data: id, area and whether a pack added it.",
            object(
                json!({"filter": {"type": "string", "description": "Part of an id or area name."}}),
                &[],
            ),
        ),
        (
            "map_info",
            "A map: its area, exits (where they lead, trigger cells, arrival), NPCs, story events and a collision summary.",
            object(json!({"map": map}), &["map"]),
        ),
        (
            "world_graph",
            "The world as a graph: counts, areas and checks; with `map`, that map's ways in and out and its checks; `edges` lists the edges too.",
            object(
                json!({
                    "map": map,
                    "edges": {"type": "string", "enum": ["none", "exits", "all"], "default": "none"},
                }),
                &[],
            ),
        ),
        (
            "path",
            "The shortest way between two maps through exits and script warps.",
            object(json!({"from": map, "to": map}), &["from", "to"]),
        ),
        (
            "section",
            "A story section as the editor reads it: one described line per statement, its Lua and a timeline summary. Opens `map` first (the section runs there).",
            object(
                json!({"map": map, "script": int("Script number."), "section": int("Section number.")}),
                &["map", "script", "section"],
            ),
        ),
        (
            "find",
            "Finds text in the story (code and lines) and in map ids: a command (give_item), a trigger (trigger(12)), a variable (var(3)), a word of a line.",
            object(
                json!({"query": {"type": "string", "minLength": 1}}),
                &["query"],
            ),
        ),
        (
            "validate",
            "What is wrong in the world (exits to missing maps or exits, arrivals in walls, maps out of reach) and in the open map's unsaved edits.",
            object(json!({}), &[]),
        ),
    ]
}

/// The tools that edit a map: exits, collision and NPCs.
pub(super) fn map_edits() -> Vec<Schema> {
    let map = map_id();
    vec![
        (
            "set_exit",
            "Makes an exit of a map lead to an exit of another (target_map null: nowhere). With `back`, that exit leads back.",
            object(
                json!({
                    "map": map,
                    "exit": int("The exit, 0 to 9."),
                    "target_map": {"type": ["string", "null"]},
                    "target_exit": int("The exit of the target the player arrives through."),
                    "back": {"type": "boolean", "default": false},
                    "dry_run": dry_run(),
                }),
                &["map", "exit", "target_map", "target_exit"],
            ),
        ),
        (
            "set_collision_rect",
            "Sets a rectangle of collision cells (corners included) to a value: 0 free, 128 wall, or a trigger value.",
            object(
                json!({
                    "map": map,
                    "column0": int("First corner's column (0-99)."),
                    "row0": int("First corner's row (0-99)."),
                    "column1": int("Second corner's column."),
                    "row1": int("Second corner's row."),
                    "value": {"type": "integer", "minimum": 0, "maximum": 255},
                    "dry_run": dry_run(),
                }),
                &["map", "column0", "row0", "column1", "row1", "value"],
            ),
        ),
        (
            "add_npc",
            "Adds an NPC slot (a copy of the last one) at a point in the original's units (x, z on the ground).",
            object(
                json!({"map": map, "x": int("x"), "z": int("z"), "dry_run": dry_run()}),
                &["map", "x", "z"],
            ),
        ),
        (
            "move_npc",
            "Moves an NPC slot to a point in the original's units.",
            object(
                json!({"map": map, "slot": int("The slot."), "x": int("x"), "z": int("z"), "dry_run": dry_run()}),
                &["map", "slot", "x", "z"],
            ),
        ),
    ]
}

/// The tools that edit the story and keep or drop the edits.
pub(super) fn story_edits() -> Vec<Schema> {
    let map = map_id();
    vec![
        (
            "edit_section",
            "Replaces a story section's code (Lua, as `section` shows it) on a map; kept as a draft of the open map until `save`.",
            object(
                json!({"map": map, "script": int("Script."), "section": int("Section."), "code": {"type": "string"}, "dry_run": dry_run()}),
                &["map", "script", "section", "code"],
            ),
        ),
        (
            "set_text",
            "Sets a dialogue line by its key (story_001.text.0002) while a map is open.",
            object(
                json!({"map": map, "key": {"type": "string"}, "text": {"type": "string"}, "dry_run": dry_run()}),
                &["map", "key", "text"],
            ),
        ),
        (
            "new_map",
            "Adds a map to the target pack: a copy of a map (its images referenced unless copy_images) or a blank one, filed under an area (loading name index), maybe connected both ways to an exit of another map.",
            object(
                json!({
                    "name": {"type": "string", "pattern": "^[a-z0-9_]{1,64}$"},
                    "title": {"type": "string", "minLength": 1},
                    "area": int("Index of data/maps' map_names."),
                    "copy_of": map,
                    "copy_images": {"type": "boolean", "default": false},
                    "keep_exits": {"type": "boolean", "default": false},
                    "width": int("Blank map: tiles across (128 px)."),
                    "height": int("Blank map: tiles down."),
                    "image": {"type": "string", "description": "Blank map: a PNG file whose sides are whole tiles."},
                    "connect_map": map,
                    "connect_exit": int("The exit of connect_map that leads in."),
                    "own_exit": int("The new map's exit that leads back."),
                    "dry_run": dry_run(),
                }),
                &["name", "title", "area"],
            ),
        ),
        (
            "save",
            "Writes the open map's edits (and story drafts) into the target pack: as a patch, or as the whole data with whole: true.",
            object(json!({"whole": {"type": "boolean", "default": false}}), &[]),
        ),
        (
            "discard",
            "Drops the open map's unsaved edits.",
            object(json!({}), &[]),
        ),
    ]
}

/// The tools that talk to a linked game.
pub(super) fn live() -> Vec<Schema> {
    let map = map_id();
    vec![
        (
            "live_connect",
            "Links to a running game: tcp:<port> or unix:<socket>.",
            object(json!({"endpoint": {"type": "string"}}), &["endpoint"]),
        ),
        (
            "live_status",
            "The linked game's mode, map, tick and running story sections.",
            object(json!({}), &[]),
        ),
        (
            "live_reload",
            "Has the game read its packs and its map again (after a save), entering by an exit when given.",
            object(json!({"exit": int("0 to 9.")}), &[]),
        ),
        (
            "probar_evento",
            "Tests a story event of a map in the game: writes the triggers and variables it needs, puts the player where it runs and starts the section.",
            object(
                json!({"map": map, "script": int("Script."), "section": int("Section.")}),
                &["map", "script", "section"],
            ),
        ),
        (
            "play_from",
            "Starts a section in the game from one of its top-level statements (0 = the first), the way the timeline's play button does.",
            object(
                json!({"map": map, "script": int("Script."), "section": int("Section."), "statement": int("Top-level statement index.")}),
                &["map", "script", "section", "statement"],
            ),
        ),
    ]
}

/// A map id argument.
fn map_id() -> Value {
    json!({"type": "string", "description": "A map id: twna01, or pack:name for a pack's map."})
}

/// An integer argument.
fn int(description: &str) -> Value {
    json!({"type": "integer", "description": description})
}
