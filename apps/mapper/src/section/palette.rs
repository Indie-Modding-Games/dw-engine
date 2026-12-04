//! The command palette and the section's Lua.

use super::*;

/// The commands to add, by what they do to the flow, and the blocks.
pub(super) fn palette(
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    block: &Block,
    selected: Option<&StmtPath>,
    stmt: Option<&Stmt>,
    actions: &mut Vec<Action>,
) {
    egui::CollapsingHeader::new(text::palette())
        .id_salt("palette")
        .default_open(true)
        .show(ui, |ui| {
            let has_block = stmt.is_some_and(|stmt| !edit::children(stmt).is_empty());
            ui.horizontal_wrapped(|ui| {
                ui.add(
                    egui::TextEdit::singleline(&mut state.palette_filter)
                        .hint_text(text::palette_filter_hint())
                        .desired_width(160.0),
                );
                ui.add_enabled(
                    has_block,
                    egui::Checkbox::new(&mut state.inside, text::insert_inside()),
                );
            });
            ui.weak(text::insert_hint());
            let at = insertion_point(block, selected, state.inside && has_block);
            let mut insert = |stmt: Stmt| {
                actions.push(Action::EditStory(StoryEdit::Insert {
                    at: at.clone(),
                    stmt,
                }));
            };
            let filter = state.palette_filter.trim().to_lowercase();
            egui::ScrollArea::vertical()
                .id_salt("palette_list")
                .max_height(180.0)
                .show(ui, |ui| {
                    for (title, flow) in [
                        (text::palette_plain(), Flow::Plain),
                        (text::palette_ends(), Flow::Ends),
                    ] {
                        ui.label(egui::RichText::new(title).strong());
                        ui.horizontal_wrapped(|ui| {
                            let commands = commands::COMMANDS.iter().filter(|command| {
                                command.palette
                                    && command.flow == flow
                                    && (filter.is_empty()
                                        || command.label().to_lowercase().contains(&filter)
                                        || command.name.contains(&filter))
                            });
                            for command in commands {
                                if ui
                                    .button(command.label())
                                    .on_hover_text(command.name)
                                    .clicked()
                                {
                                    insert(edit::new_command(command));
                                }
                            }
                        });
                    }
                    ui.label(egui::RichText::new(text::palette_blocks()).strong());
                    ui.horizontal_wrapped(|ui| {
                        if ui.button(text::new_if()).clicked() {
                            let condition = Expr::story_call("trigger", vec![Expr::Number(0)]);
                            insert(edit::new_if(condition));
                        }
                        if ui.button(text::new_end()).clicked() {
                            insert(edit::end_script());
                        }
                    });
                });
        });
}
/// The Lua tab: the code shown as text to edit, checked as it is typed.
pub(super) fn lua(
    context: &Context<'_>,
    state: &mut SectionUi,
    ui: &mut egui::Ui,
    actions: &mut Vec<Action>,
) {
    let code = context
        .mapper
        .open_code()
        .map(block_text)
        .unwrap_or_default();
    if code != state.lua_base {
        state.lua = code.clone();
        state.lua_base = code;
    }
    let parsed = parse_chunk(&state.lua);
    ui.horizontal_wrapped(|ui| {
        let ready = parsed.is_ok() && state.lua != state.lua_base;
        if ui
            .add_enabled(ready, egui::Button::new(text::apply()))
            .on_hover_text(text::lua_apply_hint())
            .clicked()
        {
            actions.push(Action::EditStory(StoryEdit::SetCode(state.lua.clone())));
        }
        match &parsed {
            Ok(_) => ui.colored_label(egui::Color32::LIGHT_GREEN, text::lua_ok()),
            Err(error) => ui.colored_label(egui::Color32::LIGHT_RED, text::lua_error(error)),
        };
    });
    egui::ScrollArea::vertical()
        .id_salt("section_lua")
        .show(ui, |ui| {
            ui.add(
                egui::TextEdit::multiline(&mut state.lua)
                    .code_editor()
                    .desired_rows(26)
                    .desired_width(f32::INFINITY),
            );
        });
}
