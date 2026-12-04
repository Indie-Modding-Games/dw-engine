//! The operands of a command, each with the field its kind asks for.

use super::*;

/// A dialogue line to give a statement of its own: the new key and the text.
pub(super) type NewLine = Option<(String, String)>;
/// The operands of a command, each by its kind.
pub(super) fn operands(
    context: &Context<'_>,
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    path: &StmtPath,
    stmt: &Stmt,
    actions: &mut Vec<Action>,
) {
    let mut edited = stmt.clone();
    let Some((name, arguments)) = edit::call_of_mut(&mut edited) else {
        ui.weak(text::nothing_to_edit());
        return;
    };
    let command = commands::command(name);
    let title = command.map_or_else(
        || name.to_owned(),
        |command| format!("{} ({})", command.label(), command.name),
    );
    ui.strong(format!("{} · {title}", text::operands()));
    if arguments.is_empty() {
        ui.weak(text::nothing_to_edit());
        return;
    }
    let mut changed = false;
    let mut new_line: NewLine = None;
    egui::Grid::new("operands").num_columns(2).show(ui, |ui| {
        for (index, argument) in arguments.iter_mut().enumerate() {
            let operand = command.and_then(|command| command.operands.get(index));
            let (label, kind) = operand.map_or(("?", OperandKind::Number), |operand| {
                (operand.name, operand.kind)
            });
            ui.monospace(label);
            let mut field = OperandField {
                context,
                state: &mut *state,
                path,
                index,
                actions: &mut *actions,
                new_line: &mut new_line,
            };
            changed |= field.show(ui, kind, argument);
            ui.end_row();
        }
    });
    if !changed {
        return;
    }
    let replace = Action::EditStory(StoryEdit::Replace {
        at: path.clone(),
        stmt: edited,
    });
    match new_line {
        Some((key, line)) => {
            actions.push(Action::BeginEdit);
            actions.push(Action::SetText { key, text: line });
            actions.push(replace);
            actions.push(Action::EndEdit);
        }
        None => actions.push(replace),
    }
}
/// One operand's field.
pub(super) struct OperandField<'a, 'b> {
    context: &'a Context<'b>,
    state: &'a mut SectionUi,
    path: &'a StmtPath,
    index: usize,
    actions: &'a mut Vec<Action>,
    new_line: &'a mut NewLine,
}
impl OperandField<'_, '_> {
    /// Shows the field; true when the operand changed.
    fn show(&mut self, ui: &mut egui::Ui, kind: OperandKind, expr: &mut Expr) -> bool {
        match (kind, expr.as_number()) {
            (OperandKind::Entity, _) => self.entity(ui, expr),
            (OperandKind::Text, _) if matches!(expr, Expr::Str(_)) => self.text_line(ui, expr),
            (OperandKind::Map, Some(index)) => self.map(ui, index, expr),
            (_, Some(number)) => self.number(ui, kind, number, expr),
            _ => self.lua(ui, expr),
        }
    }

    fn entity(&mut self, ui: &mut egui::Ui, expr: &mut Expr) -> bool {
        let mut changed = false;
        let choices = [
            (text::entity_player().to_owned(), Expr::name("PLAYER")),
            (text::entity_partner().to_owned(), Expr::name("PARTNER")),
        ]
        .into_iter()
        .chain(
            (0..mapper_core::story::MOST_NPCS as i64)
                .map(|slot| (format!("{} {slot}", text::entity_npc()), Expr::Number(slot))),
        );
        egui::ComboBox::from_id_salt(("entity", self.index))
            .selected_text(self.context.names.entity(expr))
            .show_ui(ui, |ui| {
                for (label, value) in choices {
                    if ui.selectable_label(*expr == value, label).clicked() && *expr != value {
                        *expr = value;
                        changed = true;
                    }
                }
            });
        changed
    }

    fn number(
        &mut self,
        ui: &mut egui::Ui,
        kind: OperandKind,
        number: i64,
        expr: &mut Expr,
    ) -> bool {
        let mut value = number;
        let changed = ui
            .horizontal(|ui| {
                let drag = egui::DragValue::new(&mut value);
                let drag = match kind {
                    OperandKind::Exit => drag.range(0..=9),
                    OperandKind::Section => drag
                        .range(0..=255)
                        .custom_formatter(|value, _| format!("{:#04x}", value as i64))
                        .custom_parser(|text| {
                            let text = text.trim();
                            match text.strip_prefix("0x") {
                                Some(hex) => i64::from_str_radix(hex, 16).ok().map(|n| n as f64),
                                None => text.parse().ok(),
                            }
                        }),
                    OperandKind::Trigger | OperandKind::Var => drag.range(0..=MOST_STORY_NUMBER),
                    _ => drag,
                };
                let response = ui.add(drag);
                grouped(&response, self.actions);
                let names = &self.context.names;
                match kind {
                    OperandKind::Trigger => {
                        ui.weak(names.trigger(value));
                    }
                    OperandKind::Var => {
                        ui.weak(names.var(value));
                    }
                    OperandKind::Section if value == dwe_story::events::NO_SECTION => {
                        ui.weak(text::section_none());
                    }
                    _ => {}
                }
                response.changed()
            })
            .inner;
        if changed {
            *expr = Expr::Number(value);
        }
        changed
    }

    fn map(&mut self, ui: &mut egui::Ui, index: i64, expr: &mut Expr) -> bool {
        let mut changed = false;
        let table = self.context.names.maps;
        egui::ComboBox::from_id_salt(("map", self.index))
            .selected_text(self.context.names.map(index))
            .height(320.0)
            .show_ui(ui, |ui| {
                ui.add(
                    egui::TextEdit::singleline(&mut self.state.map_filter)
                        .hint_text(text::filter_hint()),
                );
                let filter = self.state.map_filter.trim().to_lowercase();
                let maps = table
                    .maps
                    .iter()
                    .filter(|entry| entry.original_index && entry.id.contains(&filter))
                    .take(MOST_LISTED_MAPS);
                for entry in maps {
                    let chosen = i64::from(entry.index) == index;
                    if ui
                        .selectable_label(chosen, format!("{} ({})", entry.id, entry.index))
                        .clicked()
                        && !chosen
                    {
                        *expr = Expr::Number(i64::from(entry.index));
                        changed = true;
                    }
                }
            });
        changed
    }

    /// A text operand: its key, and its line to change in place or as a new line of its own.
    fn text_line(&mut self, ui: &mut egui::Ui, expr: &mut Expr) -> bool {
        let Expr::Str(key) = expr else { return false };
        let key = key.clone();
        let mapper = self.context.mapper;
        let mut changed = false;
        ui.vertical(|ui| {
            let field = Field::Operand(self.index);
            let mut typed = self.state.typed(self.path, field, &key);
            let response = ui.add(
                egui::TextEdit::singleline(&mut typed)
                    .code_editor()
                    .hint_text(text::text_key())
                    .desired_width(f32::INFINITY),
            );
            if response.changed() {
                self.state.typing = Some((self.path.clone(), field, typed.clone()));
            }
            if response.lost_focus() {
                if typed != key {
                    *expr = Expr::Str(typed);
                    changed = true;
                }
                self.state.typing = None;
            }
            let current = mapper.text_of(&key).unwrap_or_default().to_owned();
            let mut line = match &self.state.line {
                Some((known, line)) if *known == key => line.clone(),
                _ => current.clone(),
            };
            ui.label(text::text_line());
            let response = ui
                .add(
                    egui::TextEdit::multiline(&mut line)
                        .desired_rows(3)
                        .desired_width(f32::INFINITY),
                )
                .on_hover_text(text::text_line_hint());
            if response.changed() {
                self.state.line = Some((key.clone(), line.clone()));
            }
            if response.lost_focus() {
                if line != current {
                    self.actions.push(Action::SetText {
                        key: key.clone(),
                        text: line.clone(),
                    });
                }
                self.state.line = None;
            }
            if ui
                .button(text::new_line())
                .on_hover_text(text::new_line_hint())
                .clicked()
            {
                let fresh = mapper.free_text_key(self.context.open.script);
                *expr = Expr::Str(fresh.clone());
                *self.new_line = Some((fresh, line));
                self.state.line = None;
                changed = true;
            }
        });
        changed
    }

    /// An operand that is not a plain value, as Lua.
    fn lua(&mut self, ui: &mut egui::Ui, expr: &mut Expr) -> bool {
        let field = Field::Operand(self.index);
        let current = expr_text(expr);
        let mut typed = self.state.typed(self.path, field, &current);
        let mut changed = false;
        ui.vertical(|ui| {
            let response = ui.add(
                egui::TextEdit::singleline(&mut typed)
                    .code_editor()
                    .hint_text(text::expr_hint()),
            );
            if response.changed() {
                self.state.typing = Some((self.path.clone(), field, typed.clone()));
            }
            let parsed = parse_expr(&typed);
            if let Err(error) = &parsed {
                ui.colored_label(egui::Color32::LIGHT_RED, text::lua_error(error));
            }
            if response.lost_focus() {
                if let Ok(value) = parsed
                    && typed != current
                {
                    *expr = value;
                    changed = true;
                }
                self.state.typing = None;
            }
        });
        changed
    }
}
