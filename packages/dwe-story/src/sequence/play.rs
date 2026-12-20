//! "Play from here": the code that puts everyone in place and runs a section from a statement.

use super::*;

/// The code "play from here" sends for a section (the control channel's `story_run` with code):
/// first where everyone stands when `at` starts (moves of one frame, the facings and the camera,
/// as the timeline has them), then the statements before `at` that only set the story's state
/// (triggers, variables, models, NPCs...; their waits and moves dropped), then `at` and what
/// follows it in its block and in each block around it. Each top-level statement of the result
/// says the statement of the section it copies (None for the placing ones).
pub fn play_from(
    body: &Block,
    at: &StmtPath,
    sequence: &Sequence,
) -> (Block, Vec<Option<StmtPath>>) {
    let mut out = Vec::new();
    let mut origins = Vec::new();
    if let Some(start) = sequence.cue_of(at).map(|cue| cue.start) {
        for stmt in placing(sequence, start) {
            out.push(stmt);
            origins.push(None);
        }
    }
    // The blocks around `at`, outermost first, with the statement of each that holds the next.
    let mut levels: Vec<(StmtPath, &Block)> = Vec::new();
    let mut block = body;
    let mut prefix = Vec::new();
    for &(index, child) in &at.blocks {
        levels.push((
            StmtPath {
                blocks: prefix.clone(),
                index,
            },
            block,
        ));
        let Some(next) = block
            .get(index)
            .and_then(|stmt| children(stmt).get(child).copied())
        else {
            return (out, origins);
        };
        prefix.push((index, child));
        block = next;
    }
    let parent = StmtPath {
        blocks: prefix,
        index: 0,
    };
    // Before `at`: the state the statements set, outermost block first.
    for (path, block) in &levels {
        for (index, stmt) in block.iter().enumerate().take(path.index) {
            if let Some(kept) = state_only(stmt) {
                out.push(kept);
                origins.push(Some(StmtPath {
                    index,
                    ..path.clone()
                }));
            }
        }
    }
    for (index, stmt) in block.iter().enumerate().take(at.index) {
        if let Some(kept) = state_only(stmt) {
            out.push(kept);
            origins.push(Some(StmtPath {
                index,
                ..parent.clone()
            }));
        }
    }
    // From `at` on, innermost block first; a loop around it runs again whole.
    for (index, stmt) in block.iter().enumerate().skip(at.index) {
        out.push(stmt.clone());
        origins.push(Some(StmtPath {
            index,
            ..parent.clone()
        }));
    }
    for (path, block) in levels.iter().rev() {
        let around = &block[path.index];
        let first = if matches!(around.kind, StmtKind::While { .. }) {
            path.index
        } else {
            path.index + 1
        };
        for (index, stmt) in block.iter().enumerate().skip(first) {
            out.push(stmt.clone());
            origins.push(Some(StmtPath {
                index,
                ..path.clone()
            }));
        }
    }
    (out, origins)
}

/// The statements that put everyone where the timeline has them at a frame.
fn placing(sequence: &Sequence, frame: u32) -> Vec<Stmt> {
    let call = |name: &str, operands: Vec<i64>| {
        Stmt::new(StmtKind::Call(Expr::story_call(
            name,
            operands.into_iter().map(Expr::Number).collect(),
        )))
    };
    let entity = |id: i64| match id {
        PLAYER => Expr::field(Expr::name("story"), "PLAYER"),
        PARTNER => Expr::field(Expr::name("story"), "PARTNER"),
        id => Expr::Number(id),
    };
    let moved: Vec<Track> = sequence
        .segments
        .iter()
        .filter(|segment| segment.start < frame)
        .map(|segment| segment.track)
        .collect();
    let mut stmts = Vec::new();
    let mut turns = Vec::new();
    for id in sequence.actors() {
        let track = Track::Actor(id);
        if !moved.contains(&track) {
            continue;
        }
        let Some(pose) = sequence.pose_at(track, frame as f32) else {
            continue;
        };
        let (x, z) = original_point(pose.position);
        stmts.push(Stmt::new(StmtKind::Call(Expr::story_call(
            "entity_move_to",
            vec![
                entity(id),
                Expr::Number(x),
                Expr::Number(z),
                Expr::Number(1),
                Expr::Number(0),
            ],
        ))));
        turns.push(Stmt::new(StmtKind::Call(Expr::story_call(
            "entity_set_rotation",
            vec![entity(id), Expr::Number(rotation_of(pose.yaw))],
        ))));
    }
    if moved.contains(&Track::Camera)
        && let Some(pose) = sequence.pose_at(Track::Camera, frame as f32)
    {
        let (x, z) = original_point(pose.position);
        stmts.push(call("move_camera_to", vec![1, x, z]));
    }
    if stmts.is_empty() {
        return stmts;
    }
    // A turn fills the same slot as a move: it waits for the moves to end first.
    stmts.push(call("wait_for_entity", vec![WAIT_ALL]));
    if !turns.is_empty() {
        stmts.extend(turns);
        stmts.push(call("wait_for_entity", vec![WAIT_ALL]));
    }
    stmts
}

/// A statement before "play from here"'s start as it runs there: only what sets the story's
/// state (None when nothing is left). A choice keeps its local with the first option.
fn state_only(stmt: &Stmt) -> Option<Stmt> {
    let mut kept = stmt.clone();
    match &mut kept.kind {
        StmtKind::Call(call) => match call.story_call_name() {
            Some((name, _)) if sets_state(name) => Some(kept),
            _ => None,
        },
        StmtKind::Local { value, .. } | StmtKind::Assign { value, .. } => {
            if let Some((name, _)) = value.story_call_name()
                && !sets_state(name)
            {
                *value = Expr::Number(0);
            }
            Some(kept)
        }
        StmtKind::If { arms, otherwise } => {
            for (_, body) in arms.iter_mut() {
                *body = body.iter().filter_map(state_only).collect();
            }
            if let Some(body) = otherwise {
                *body = body.iter().filter_map(state_only).collect();
            }
            Some(kept)
        }
        StmtKind::Do(body) => {
            *body = body.iter().filter_map(state_only).collect();
            Some(kept)
        }
        // A guard keeps its section's ends; routines and loops would run their waits again.
        StmtKind::Return(_) | StmtKind::Comment(_) => Some(kept),
        StmtKind::While { .. } | StmtKind::Function { .. } | StmtKind::Break => None,
    }
}
