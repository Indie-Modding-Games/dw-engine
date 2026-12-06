//! The tools that read the story: a section as the editor reads it, and finding text.

use super::*;

/// The statements of a block as described lines, indented by depth, with their paths.
pub(super) fn describe(
    names: &Names<'_>,
    block: &Block,
    blocks: &[(usize, usize)],
    depth: usize,
    out: &mut Vec<Value>,
) {
    for (index, stmt) in block.iter().enumerate() {
        if matches!(stmt.kind, StmtKind::Comment(_)) {
            continue;
        }
        let mut line = format!("{}{}", "  ".repeat(depth), names.stmt(stmt));
        if depth == 0 {
            line = format!("[{index}] {line}");
        }
        out.push(Value::String(line));
        let inner: Vec<&Block> = match &stmt.kind {
            StmtKind::If { arms, otherwise } => arms
                .iter()
                .map(|(_, block)| block)
                .chain(otherwise.as_ref())
                .collect(),
            StmtKind::While { body, .. } | StmtKind::Do(body) => vec![body],
            _ => Vec::new(),
        };
        for (arm, inner) in inner.into_iter().enumerate() {
            let mut path = blocks.to_vec();
            path.push((index, arm));
            describe(names, inner, &path, depth + 1, out);
        }
    }
}

pub(super) fn open_section(server: &mut Server, arguments: &Value) -> Result<(u16, u16), String> {
    open(server, string(arguments, "map")?)?;
    let script: u16 = small(arguments, "script")?;
    let section: u16 = small(arguments, "section")?;
    server.mapper.apply(Action::OpenSection { script, section });
    if server.mapper.open_code().is_none() {
        return Err(format!("script {script} has no section {section}"));
    }
    Ok((script, section))
}

pub(super) fn section(server: &mut Server, arguments: &Value) -> Result<Value, String> {
    let (script, section) = open_section(server, arguments)?;
    let mapper = &server.mapper;
    let content = mapper.content.as_ref().ok_or("no content")?;
    let code = mapper.open_code().ok_or("no section is open")?;
    let names = Names {
        story: &mapper.story_names,
        texts: &mapper.story.texts,
        maps: &content.table,
    };
    let mut lines = Vec::new();
    describe(&names, code, &[], 0, &mut lines);
    let timeline = mapper.sequence().map(|sequence| {
        json!({
            "cues": sequence.cues.len(),
            "frames": sequence.length,
            "seconds": f64::from(sequence.length) / f64::from(dwe_story::sequence::FRAMES_PER_SECOND),
            "ends_with_map_change": sequence.ends,
            "commands": sequence.cues.iter().map(|cue| format!("{} @{} +{}", cue.command, cue.start, cue.frames)).collect::<Vec<_>>(),
        })
    });
    Ok(json!({
        "script": script,
        "section": section,
        "from": mapper.open_origin(),
        "lines": lines,
        "lua": dwe_story::write::block_text(code),
        "timeline": timeline,
    }))
}

pub(super) fn find(server: &mut Server, query: &str) -> Result<Value, String> {
    let needle = query.to_lowercase();
    let content = server.mapper.content.as_ref().ok_or("no content")?;
    let vfs = content.vfs();
    let mut found: Vec<Value> = content
        .table
        .maps
        .iter()
        .filter(|entry| entry.id.contains(&needle))
        .map(|entry| json!({"kind": "map", "map": entry.id}))
        .collect();
    let ids: Vec<AssetId> = vfs
        .ids()
        .filter(|id| {
            let id = id.as_str();
            id.starts_with("story/") || id.starts_with("text/en/story_")
        })
        .cloned()
        .collect();
    for id in ids {
        let Ok(text) = vfs.read_text(&id) else {
            continue;
        };
        if !find_in_file(&id, &text, &needle, &mut found) {
            break;
        }
    }
    Ok(json!({"count": found.len(), "complete": found.len() < MOST_FOUND, "found": found}))
}

/// Adds the lines of a story file that hold the needle, with their section; false once
/// `MOST_FOUND` are found.
fn find_in_file(id: &AssetId, text: &str, needle: &str, found: &mut Vec<Value>) -> bool {
    let mut section = None;
    for (number, line) in text.lines().enumerate() {
        if let Some(hex) = line.trim().strip_prefix("-- section 0x") {
            section = u32::from_str_radix(hex.trim(), 16).ok();
        }
        if !line.to_lowercase().contains(needle) || line.trim_start().starts_with("--") {
            continue;
        }
        found.push(json!({
            "kind": if id.as_str().starts_with("text/") { "line" } else { "code" },
            "file": id.as_str(),
            "section": section,
            "line": number + 1,
            "text": line.trim(),
        }));
        if found.len() >= MOST_FOUND {
            return false;
        }
    }
    true
}
