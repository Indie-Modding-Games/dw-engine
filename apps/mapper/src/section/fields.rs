//! The fields of the chosen statement: its condition, with the quick comparisons.

use super::*;

/// The fields of the statement selected: an `if`'s or a loop's conditions, or a command's
/// operands.
pub(super) fn fields(
    context: &Context<'_>,
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    path: &StmtPath,
    stmt: &Stmt,
    actions: &mut Vec<Action>,
) {
    match &stmt.kind {
        StmtKind::If { arms, .. } if is_link(&stmt.kind).is_none() => {
            for (arm, (condition, _)) in arms.iter().enumerate() {
                condition_field(context, state, ui, path, arm, condition, actions);
            }
        }
        StmtKind::While { condition, .. } if *condition != Expr::Bool(true) => {
            condition_field(context, state, ui, path, 0, condition, actions);
        }
        _ => operands(context, state, ui, path, stmt, actions),
    }
}
/// A condition: as Lua to type, in words, and quick fields when it is simple.
fn condition_field(
    context: &Context<'_>,
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    path: &StmtPath,
    arm: usize,
    condition: &Expr,
    actions: &mut Vec<Action>,
) {
    let field = Field::Condition(arm);
    ui.strong(text::arm_label(arm));
    let current = expr_text(condition);
    let mut typed = state.typed(path, field, &current);
    let response = ui.add(
        egui::TextEdit::singleline(&mut typed)
            .code_editor()
            .hint_text(text::expr_hint())
            .desired_width(f32::INFINITY),
    );
    if response.changed() {
        state.typing = Some((path.clone(), field, typed.clone()));
    }
    let parsed = parse_expr(&typed);
    if let Err(error) = &parsed {
        ui.colored_label(egui::Color32::LIGHT_RED, text::lua_error(error));
    }
    if response.lost_focus() {
        if let Ok(condition) = parsed
            && typed != current
        {
            actions.push(Action::EditStory(StoryEdit::SetCondition {
                at: path.clone(),
                arm,
                condition,
            }));
        }
        state.typing = None;
    }
    ui.weak(context.names.condition(condition));
    quick_condition(context, ui, path, arm, condition, actions);
    ui.add_space(4.0);
}
/// The comparisons the quick fields offer.
pub(super) const COMPARISONS: [BinOp; 6] = [
    BinOp::Eq,
    BinOp::Ne,
    BinOp::Lt,
    BinOp::Le,
    BinOp::Gt,
    BinOp::Ge,
];
/// A trigger on or off, or a variable compared with a number, without typing Lua.
fn quick_condition(
    context: &Context<'_>,
    ui: &mut egui::Ui,
    path: &StmtPath,
    arm: usize,
    condition: &Expr,
    actions: &mut Vec<Action>,
) {
    let simple = SimpleCondition::of(condition);
    let mut choice = simple;
    let number = match simple {
        Some(SimpleCondition::Trigger { number, .. } | SimpleCondition::Var { number, .. }) => {
            number
        }
        None => 0,
    };
    let kind_label = |choice: Option<SimpleCondition>| match choice {
        Some(SimpleCondition::Trigger { on: true, .. }) => text::quick_trigger_on(),
        Some(SimpleCondition::Trigger { on: false, .. }) => text::quick_trigger_off(),
        Some(SimpleCondition::Var { .. }) => text::quick_var(),
        None => text::quick_other(),
    };
    ui.horizontal_wrapped(|ui| {
        egui::ComboBox::from_id_salt(("quick_kind", arm))
            .selected_text(kind_label(simple))
            .show_ui(ui, |ui| {
                for option in [
                    SimpleCondition::Trigger { number, on: true },
                    SimpleCondition::Trigger { number, on: false },
                    SimpleCondition::Var {
                        number,
                        op: BinOp::Eq,
                        value: 0,
                    },
                ] {
                    let same = kind_label(Some(option)) == kind_label(simple);
                    if ui
                        .selectable_label(same, kind_label(Some(option)))
                        .clicked()
                        && !same
                    {
                        choice = Some(option);
                    }
                }
            });
        match &mut choice {
            Some(SimpleCondition::Trigger { number, .. }) => {
                let response = ui.add(egui::DragValue::new(number).range(0..=MOST_STORY_NUMBER));
                grouped(&response, actions);
                ui.weak(context.names.trigger(*number));
            }
            Some(SimpleCondition::Var { number, op, value }) => {
                let response = ui.add(egui::DragValue::new(number).range(0..=MOST_STORY_NUMBER));
                grouped(&response, actions);
                egui::ComboBox::from_id_salt(("quick_op", arm))
                    .selected_text(op.symbol())
                    .width(48.0)
                    .show_ui(ui, |ui| {
                        for known in COMPARISONS {
                            ui.selectable_value(op, known, known.symbol());
                        }
                    });
                let response = ui.add(egui::DragValue::new(value));
                grouped(&response, actions);
                ui.weak(context.names.var(*number));
            }
            None => {}
        }
    });
    if choice != simple
        && let Some(choice) = choice
    {
        actions.push(Action::EditStory(StoryEdit::SetCondition {
            at: path.clone(),
            arm,
            condition: choice.expr(),
        }));
    }
}
