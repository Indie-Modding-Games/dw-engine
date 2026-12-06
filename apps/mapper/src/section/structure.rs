//! The section's structure as rows: one per statement, with where a new one goes.

use super::*;

/// A line of the statement list.
#[derive(Clone, Debug, PartialEq)]
pub(super) struct Row {
    path: StmtPath,
    depth: usize,
    text: String,
    kind: RowKind,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum RowKind {
    Stmt,
    /// An `elseif` or `else` line (it selects its `if`).
    Arm,
    /// The place of an empty block, to insert into.
    Empty,
}
/// The lines of a block and of the blocks inside it, in order.
fn collect(
    context: &Context<'_>,
    block: &Block,
    parent: Option<(&StmtPath, usize)>,
    depth: usize,
    out: &mut Vec<Row>,
) {
    let path_of = |index| match parent {
        None => StmtPath::top(index),
        Some((path, child)) => path.child(child, index),
    };
    if block.is_empty() && parent.is_some() {
        out.push(Row {
            path: path_of(0),
            depth,
            text: text::empty_block().to_owned(),
            kind: RowKind::Empty,
        });
        return;
    }
    for (index, stmt) in block.iter().enumerate() {
        let path = path_of(index);
        out.push(Row {
            path: path.clone(),
            depth,
            text: stmt_line(context, stmt),
            kind: RowKind::Stmt,
        });
        // A routine call that may end the script reads as one line.
        if is_link(&stmt.kind).is_some() {
            continue;
        }
        match &stmt.kind {
            StmtKind::If { arms, otherwise } => {
                for (arm, (condition, body)) in arms.iter().enumerate() {
                    if arm > 0 {
                        out.push(Row {
                            path: path.clone(),
                            depth,
                            text: format!(
                                "{} {}",
                                text::arm_elseif(),
                                context.names.condition(condition)
                            ),
                            kind: RowKind::Arm,
                        });
                    }
                    collect(context, body, Some((&path, arm)), depth + 1, out);
                }
                if let Some(body) = otherwise {
                    out.push(Row {
                        path: path.clone(),
                        depth,
                        text: text::arm_else().to_owned(),
                        kind: RowKind::Arm,
                    });
                    collect(context, body, Some((&path, arms.len())), depth + 1, out);
                }
            }
            StmtKind::While { body, .. } | StmtKind::Do(body) | StmtKind::Function { body, .. } => {
                collect(context, body, Some((&path, 0)), depth + 1, out);
            }
            _ => {}
        }
    }
}
/// Where the palette inserts: after the statement selected (into its block when asked and it has
/// one), in the empty block selected, or before the section's last top-level `return`.
pub(super) fn insertion_point(
    block: &Block,
    selected: Option<&StmtPath>,
    inside: bool,
) -> StmtPath {
    let Some(path) = selected else {
        let end = block
            .iter()
            .rposition(|stmt| matches!(stmt.kind, StmtKind::Return(_)))
            .unwrap_or(block.len());
        return StmtPath::top(end);
    };
    match edit::stmt_at(block, path) {
        Some(stmt) if inside && !edit::children(stmt).is_empty() => path.child(0, 0),
        Some(_) => StmtPath {
            blocks: path.blocks.clone(),
            index: path.index + 1,
        },
        None => path.clone(),
    }
}
/// The structure tab: the buttons for the statement selected, the list, its fields and the
/// palette.
pub(super) fn structure(
    context: &Context<'_>,
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    actions: &mut Vec<Action>,
) {
    let empty = Block::new();
    let code = context.mapper.open_code();
    if code.is_none() {
        ui.colored_label(crate::events::colors::MISSING, text::no_section_code());
    }
    let block = code.unwrap_or(&empty);
    let selected = context.open.selected.as_ref();
    let stmt = selected.and_then(|path| edit::stmt_at(block, path));
    ui.horizontal_wrapped(|ui| {
        let has = stmt.is_some();
        for (label, later) in [(text::up(), false), (text::down(), true)] {
            if ui.add_enabled(has, egui::Button::new(label)).clicked()
                && let Some(at) = selected
            {
                actions.push(Action::EditStory(StoryEdit::Move {
                    at: at.clone(),
                    later,
                }));
            }
        }
        if ui
            .add_enabled(has, egui::Button::new(text::delete_stmt()))
            .clicked()
            && let Some(at) = selected
        {
            actions.push(Action::EditStory(StoryEdit::Remove(at.clone())));
        }
        if let Some(routine) = stmt.and_then(routine_of)
            && ui
                .button(format!("{} {routine}", text::open_routine()))
                .clicked()
        {
            actions.push(Action::OpenRoutine(Some(routine.to_owned())));
        }
    });
    let mut rows = Vec::new();
    collect(context, block, None, 0, &mut rows);
    egui::ScrollArea::vertical()
        .id_salt("section_lines")
        .max_height(290.0)
        .auto_shrink([false, true])
        .show(ui, |ui| {
            ui.style_mut().wrap_mode = Some(egui::TextWrapMode::Truncate);
            for row in &rows {
                ui.horizontal(|ui| {
                    ui.add_space(row.depth as f32 * INDENT);
                    let chosen = row.kind != RowKind::Arm && selected == Some(&row.path);
                    let label = match row.kind {
                        RowKind::Stmt => egui::RichText::new(&row.text),
                        RowKind::Arm => egui::RichText::new(&row.text).italics(),
                        RowKind::Empty => egui::RichText::new(&row.text).weak(),
                    };
                    if ui.selectable_label(chosen, label).clicked() {
                        actions.push(Action::SelectStmt(Some(row.path.clone())));
                    }
                });
            }
        });
    ui.separator();
    match (selected, stmt) {
        (Some(path), Some(stmt)) => fields(context, state, ui, path, stmt, actions),
        _ => {
            ui.weak(text::select_a_line());
        }
    }
    ui.separator();
    palette(state, ui, block, selected, stmt, actions);
}
