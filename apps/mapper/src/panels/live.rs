//! The live link's details: the game's state, its story and the log.

use super::*;

pub(super) fn live_details(app: &mut MapperApp, ui: &mut egui::Ui) {
    ui.strong(text::live());
    let live = &mut app.live;
    ui.add(egui::TextEdit::singleline(&mut live.endpoint).hint_text(text::live_endpoint_hint()));
    let mut open = None;
    ui.horizontal(|ui| {
        if live.is_linked() {
            if ui.button(text::live_disconnect()).clicked() {
                live.disconnect();
            }
            if ui.button(text::live_follow()).clicked() {
                open = live
                    .view
                    .as_ref()
                    .and_then(|view| view.map().map(str::to_owned));
            }
        } else if ui.button(text::live_connect()).clicked() {
            live.connect();
        }
    });
    ui.checkbox(&mut live.follow, text::live_follow_mode())
        .on_hover_text(text::live_follow_hint());
    ui.checkbox(&mut live.preview, text::live_preview())
        .on_hover_text(text::live_preview_hint());
    let mut reload_on_save = app.mapper.reload_on_save();
    let reload_toggled = ui
        .checkbox(&mut reload_on_save, text::reload_on_save())
        .changed();
    if live.is_connected() {
        let paused = live.view.as_ref().is_some_and(|view| view.paused);
        ui.horizontal(|ui| {
            if paused {
                if ui.button(text::live_resume()).clicked() {
                    live.send(Command::Resume);
                }
            } else if ui.button(text::live_pause()).clicked() {
                live.send(Command::Pause);
            }
            if ui
                .add_enabled(paused, egui::Button::new(text::live_step()))
                .on_hover_text(text::live_step_hint())
                .clicked()
            {
                live.send(Command::Advance(1));
            }
            if ui
                .add_enabled(paused, egui::Button::new(text::live_step_second()))
                .clicked()
            {
                live.send(Command::Advance(60));
            }
        });
        if ui.button(text::live_reload()).clicked() {
            live.reload();
        }
        let mut overlay = live.overlay;
        if ui.checkbox(&mut overlay, text::live_overlay()).changed() {
            live.set_overlay(overlay);
        }
    }
    ui.weak(live.summary());
    story_panel(app, ui);
    crate::probe::diff_lines(app, ui);
    log_panel(app, ui);
    if reload_toggled {
        app.apply(Action::SetReloadOnSave(reload_on_save));
    }
    if let Some(map) = open {
        app.apply(Action::OpenMap(map));
    }
}

/// The story's state read from the game, with the labels of `story/names`, a filter, and writes
/// of a trigger or a variable for testing events.
fn story_panel(app: &mut MapperApp, ui: &mut egui::Ui) {
    let names = &app.mapper.story_names;
    let live = &mut app.live;
    egui::CollapsingHeader::new(text::story())
        .id_salt("story")
        .show(ui, |ui| {
            ui.horizontal(|ui| {
                let mut follow = live.story_follow;
                if ui.checkbox(&mut follow, text::story_follow()).changed() {
                    live.set_story_follow(follow);
                }
                if ui
                    .add_enabled(live.is_connected(), egui::Button::new(text::live_story()))
                    .clicked()
                {
                    live.send(Command::ReadStory);
                }
            });
            ui.add(
                egui::TextEdit::singleline(&mut live.story_filter)
                    .hint_text(text::story_filter_hint()),
            );
            if let Some(story) = &live.story {
                story_details(names, story, &live.story_filter, ui);
            }
            if live.is_connected() {
                story_writes(live, ui);
            }
        });
}

fn story_writes(live: &mut crate::live::LivePanel, ui: &mut egui::Ui) {
    ui.add_space(4.0);
    ui.weak(text::story_set_hint());
    ui.horizontal(|ui| {
        ui.label(text::story_trigger());
        ui.add(egui::DragValue::new(&mut live.story_trigger).range(0..=u16::MAX));
        if ui.button(text::story_set_on()).clicked() {
            live.write_story(StoryWrite::Trigger {
                number: live.story_trigger,
                on: true,
            });
        }
        if ui.button(text::story_set_off()).clicked() {
            live.write_story(StoryWrite::Trigger {
                number: live.story_trigger,
                on: false,
            });
        }
    });
    ui.horizontal(|ui| {
        ui.label(text::story_variable());
        ui.add(egui::DragValue::new(&mut live.story_variable).range(0..=u16::MAX));
        ui.label("=");
        ui.add(egui::DragValue::new(&mut live.story_value));
        if ui.button(text::story_set_value()).clicked() {
            live.write_story(StoryWrite::Variable {
                number: live.story_variable,
                value: live.story_value,
            });
        }
    });
}

/// Whether a numbered story entry matches the filter: by its number or its label.
fn story_match(filter: &str, number: u32, name: Option<&str>) -> bool {
    let filter = filter.trim().to_lowercase();
    filter.is_empty()
        || number.to_string().contains(&filter)
        || name.is_some_and(|name| name.to_lowercase().contains(&filter))
}

fn story_details(names: &dwe_map::StoryNames, story: &StoryState, filter: &str, ui: &mut egui::Ui) {
    ui.add_space(6.0);
    let map = story.map.as_deref().unwrap_or("—");
    ui.strong(format!("{} · {map} · tick {}", text::story(), story.tick));
    if let Some(stage) = &story.stage {
        ui.label(format!("{}: {stage}", text::story_stage()));
    }
    let script = story
        .map_script
        .map_or_else(|| "—".to_owned(), |script| script.to_string());
    ui.label(format!("{}: {script}", text::story_script()));
    let sections = if story.sections.is_empty() {
        text::story_none().to_owned()
    } else {
        story
            .sections
            .iter()
            .map(|section| format!("{}:{}", section.script, section.section))
            .collect::<Vec<_>>()
            .join(", ")
    };
    let sections = format!("{}: {sections}", text::story_sections());
    if story.busy {
        ui.colored_label(egui::Color32::YELLOW, sections);
    } else {
        ui.label(sections);
    }
    ui.label(text::story_triggers());
    egui::Grid::new("story_triggers")
        .striped(true)
        .show(ui, |ui| {
            for &trigger in &story.triggers {
                let name = names.trigger(trigger);
                if story_match(filter, trigger, name) {
                    ui.monospace(text::named(trigger, name));
                    ui.end_row();
                }
            }
        });
    ui.label(text::story_variables());
    egui::Grid::new("story_variables")
        .striped(true)
        .show(ui, |ui| {
            for &(variable, value) in &story.variables {
                let name = names.variable(variable);
                if story_match(filter, variable, name) {
                    ui.monospace(text::named(variable, name));
                    ui.monospace(value.to_string());
                    ui.end_row();
                }
            }
        });
}

/// The game's warnings and errors, newest last.
fn log_panel(app: &mut MapperApp, ui: &mut egui::Ui) {
    let live = &mut app.live;
    egui::CollapsingHeader::new(format!("{} ({})", text::live_log(), live.log.len()))
        .id_salt("game_log")
        .show(ui, |ui| {
            if live.log.is_empty() {
                ui.weak(text::live_log_empty());
                return;
            }
            if ui.small_button(text::clear()).clicked() {
                live.log.clear();
                return;
            }
            egui::ScrollArea::vertical()
                .id_salt("game_log_lines")
                .max_height(220.0)
                .stick_to_bottom(true)
                .show(ui, |ui| {
                    for entry in &live.log {
                        let color = match entry.level {
                            LogLevel::Error => egui::Color32::LIGHT_RED,
                            LogLevel::Warning => egui::Color32::YELLOW,
                        };
                        ui.add(
                            egui::Label::new(
                                egui::RichText::new(&entry.text).monospace().color(color),
                            )
                            .wrap(),
                        );
                    }
                });
        });
}
