//! The tools that edit: exits, collision, NPCs, sections, new maps, and saving.

use dwe_map::MapDocument;
use mapper_core::Mapper;

use super::*;

/// What an edit can change: the map, and how many scripts and texts are drafted.
fn edit_state(mapper: &Mapper) -> Option<(MapDocument, usize, usize)> {
    mapper.map.as_ref().map(|shown| {
        (
            shown.document.clone(),
            shown.drafts.scripts.len(),
            shown.drafts.texts.len(),
        )
    })
}

/// Applies edits to a map as one undo step: with `dry_run`, answers the patch and undoes them.
pub(super) fn edit_map(
    server: &mut Server,
    arguments: &Value,
    actions: Vec<Action>,
) -> Result<Value, String> {
    let map = string(arguments, "map")?.to_owned();
    open(server, &map)?;
    let before = edit_state(&server.mapper);
    server.mapper.apply(Action::BeginEdit);
    for action in actions {
        server.mapper.apply(action);
    }
    server.mapper.apply(Action::EndEdit);
    let problems = errors(&mut server.mapper);
    let after = edit_state(&server.mapper);
    let changed = before != after;
    if !problems.is_empty() || !changed {
        if changed {
            server.mapper.apply(Action::Undo);
        }
        let why = if problems.is_empty() {
            "nothing changed".to_owned()
        } else {
            problems.join("; ")
        };
        return Err(format!("{map}: {why}"));
    }
    let patch = server.mapper.preview_patch().map(|(_, text)| text);
    let texts = server
        .mapper
        .map
        .as_ref()
        .map(|shown| shown.drafts.texts.clone())
        .unwrap_or_default();
    let dry = flag(arguments, "dry_run");
    if dry {
        server.mapper.apply(Action::Undo);
    }
    Ok(json!({
        "map": map,
        "dry_run": dry,
        "kept": !dry,
        "patch": patch,
        "texts": texts,
    }))
}

pub(super) fn set_exit(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    let map = string(arguments, "map")?;
    let exit: i32 = small(arguments, "exit")?;
    let target_exit: i32 = small(arguments, "target_exit")?;
    let target = arguments.get("target_map").and_then(Value::as_str);
    open(server, map)?;
    let shown = server.mapper.map.as_ref().ok_or("no map is open")?;
    let mut warp = shown
        .document
        .warp(exit)
        .cloned()
        .ok_or_else(|| format!("{map} has no exit {exit}"))?;
    match target {
        Some(target) => {
            let content = server.mapper.content.as_ref().ok_or("no content")?;
            let entry = content
                .table
                .find(target)
                .ok_or_else(|| format!("there is no map '{target}'"))?;
            warp.target_map_id = Some(target.to_owned());
            warp.target_map = if entry.original_index {
                entry.index
            } else {
                -1
            };
            warp.target_exit = target_exit;
        }
        None => {
            warp.target_map_id = None;
            warp.target_map = -1;
            warp.target_exit = -1;
        }
    }
    let mut answer = edit_map(server, arguments, vec![Action::SetWarp(warp)])?;
    if flag(arguments, "back")
        && let Some(target) = target
    {
        if flag(arguments, "dry_run") {
            answer["back"] = json!(format!(
                "{target}:{target_exit} → {map}:{exit} (written on save as a patch of {target})"
            ));
        } else {
            server.mapper.apply(Action::Connect(Connect {
                from: target.to_owned(),
                exit: target_exit,
                to: map.to_owned(),
                to_exit: exit,
                back: false,
            }));
            let problems = errors(&mut server.mapper);
            if !problems.is_empty() {
                return Err(problems.join("; "));
            }
            answer["back"] = json!(format!(
                "{target}:{target_exit} → {map}:{exit} (patch written)"
            ));
        }
    }
    Ok(answer)
}

pub(super) fn moved_npc(
    server: &Server,
    slot: usize,
    arguments: &Value,
) -> Result<dwe_map::Npc, String> {
    let shown = server.mapper.map.as_ref().ok_or("no map is open")?;
    let mut npc = shown
        .document
        .npcs
        .get(slot)
        .cloned()
        .ok_or_else(|| format!("there is no NPC slot {slot}"))?;
    npc.position.x = small(arguments, "x")?;
    npc.position.z = small(arguments, "z")?;
    Ok(npc)
}

pub(super) fn add_npc(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    let map = string(arguments, "map")?;
    open(server, map)?;
    let count = server
        .mapper
        .map
        .as_ref()
        .map_or(0, |shown| shown.document.npcs.len());
    let dry = flag(arguments, "dry_run");
    // Adding grows the list: a patch cannot say it, so the map is saved whole.
    let added = edit_map(server, &json!({"map": map}), vec![Action::AddNpc(None)])?;
    let npc = moved_npc(server, count, arguments)?;
    let mut answer = edit_map(
        server,
        &json!({"map": map}),
        vec![Action::SetNpc { slot: count, npc }],
    )
    .unwrap_or(added);
    answer["slot"] = json!(count);
    answer["note"] = json!("a map whose NPC slots grew is saved whole");
    if dry {
        server.mapper.apply(Action::Undo);
        server.mapper.apply(Action::Undo);
        answer["dry_run"] = json!(true);
        answer["kept"] = json!(false);
    }
    Ok(answer)
}

pub(super) fn edit_section(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    story::open_section(server, arguments)?;
    let code = string(arguments, "code")?.to_owned();
    let mut answer = edit_map(
        server,
        arguments,
        vec![Action::EditStory(StoryEdit::SetCode(code))],
    )?;
    if !flag(arguments, "dry_run")
        && let Some(code) = server.mapper.open_code()
    {
        answer["lua"] = json!(dwe_story::write::block_text(code));
    }
    Ok(answer)
}

pub(super) fn new_map(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    let template = match arguments.get("copy_of").and_then(Value::as_str) {
        Some(from) => Template::Copy {
            from: from.to_owned(),
            copy_images: flag(arguments, "copy_images"),
            keep_exits: flag(arguments, "keep_exits"),
        },
        None => Template::Blank {
            width: small(arguments, "width").unwrap_or(5),
            height: small(arguments, "height").unwrap_or(4),
            image: arguments
                .get("image")
                .and_then(Value::as_str)
                .map(Into::into),
        },
    };
    let connect = arguments
        .get("connect_map")
        .and_then(Value::as_str)
        .map(|map| Connection {
            map: map.to_owned(),
            exit: small(arguments, "connect_exit").unwrap_or(0),
            own_exit: small(arguments, "own_exit").unwrap_or(0),
        });
    let new = NewMap {
        name: string(arguments, "name")?.to_owned(),
        title: string(arguments, "title")?.to_owned(),
        loading_name: small(arguments, "area")?,
        template,
        connect,
    };
    if flag(arguments, "dry_run") {
        let mapper = &server.mapper;
        let target = mapper
            .current_target()
            .ok_or("no target pack: start with --target")?;
        let content = mapper.content.as_ref().ok_or("no content")?;
        let pack = content
            .vfs()
            .packs()
            .iter()
            .find(|pack| pack.root == target.root)
            .ok_or("the target is not mounted")?;
        let plan = new_map::plan_new_map(content.vfs(), &content.table, &mapper.bands, pack, &new)
            .map_err(|error| error.to_string())?;
        let files: Vec<Value> = plan
            .ops
            .iter()
            .map(|op| match op {
                new_map::FileOp::Write { path, bytes } => {
                    json!({"write": path, "bytes": bytes.len()})
                }
                new_map::FileOp::Copy { from, to } => json!({"copy": from, "to": to}),
                new_map::FileOp::Remove(path) => json!({"remove": path}),
            })
            .collect();
        return Ok(json!({"id": plan.id, "dry_run": true, "files": files,
                         "back": new.connect.as_ref().map(|c| format!("{}:{} → {}:{}", c.map, c.exit, plan.id, c.own_exit))}));
    }
    if server.mapper.is_dirty() {
        return Err("the open map has unsaved edits: save or discard them first".to_owned());
    }
    server.mapper.apply(Action::NewMap(new));
    let problems = errors(&mut server.mapper);
    if !problems.is_empty() {
        return Err(problems.join("; "));
    }
    let id = server
        .mapper
        .map
        .as_ref()
        .map(|shown| shown.document.id.clone())
        .ok_or("the new map did not open")?;
    Ok(json!({"id": id, "dry_run": false}))
}

pub(super) fn save(server: &mut Server, whole: bool) -> Result<Value, String> {
    let mapper = &mut server.mapper;
    let map = mapper
        .map
        .as_ref()
        .map(|shown| shown.document.id.clone())
        .ok_or("no map is open")?;
    if mapper.current_target().is_none() {
        return Err("no target pack: start with --target".to_owned());
    }
    let saves = mapper.saves;
    let mode = if whole {
        SaveMode::WholeData
    } else {
        SaveMode::Patch
    };
    mapper.apply(Action::Save(mode));
    let problems: Vec<String> = mapper
        .save_problems
        .iter()
        .filter(|problem| problem.is_error())
        .map(mapper_core::text::problem)
        .chain(
            mapper
                .story_problems
                .iter()
                .filter(|p| p.is_error())
                .map(|p| format!("{p:?}")),
        )
        .collect();
    let mut found = errors(mapper);
    found.extend(problems);
    if mapper.saves == saves || !found.is_empty() {
        return Err(format!("{map} was not saved: {}", found.join("; ")));
    }
    let target = mapper.current_target().map(|target| target.id);
    Ok(json!({"map": map, "saved_in": target}))
}
