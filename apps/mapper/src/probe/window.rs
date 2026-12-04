//! The question before a test: what it writes, what it cannot, and where the player goes.

use super::*;

pub fn show(app: &mut MapperApp, ctx: &egui::Context) {
    let Stage::Asking { plan, .. } = &app.probe.stage else {
        return;
    };
    let mut open = true;
    let mut run = false;
    let mut cancel = false;
    let title = if app.probe.run.is_some() {
        text::play_title()
    } else {
        text::test_title()
    };
    egui::Window::new(title)
        .open(&mut open)
        .collapsible(false)
        .resizable(false)
        .show(ctx, |ui| {
            ui.strong(&app.probe.event);
            ui.add_space(4.0);
            if app.mapper.is_dirty() {
                ui.colored_label(egui::Color32::YELLOW, text::test_unsaved());
            }
            write_lines(ui, &app.mapper, plan);
            place_lines(ui, plan);
            if app.probe.run.is_some() {
                ui.label(text::play_starts());
            }
            ui.add_space(6.0);
            ui.horizontal(|ui| {
                let connected = app.live.is_connected();
                let confirm = if app.probe.run.is_some() {
                    text::play()
                } else {
                    text::test_run()
                };
                if ui
                    .add_enabled(connected, egui::Button::new(confirm))
                    .on_disabled_hover_text(text::test_event_offline())
                    .clicked()
                {
                    run = true;
                }
                if ui.button(text::test_cancel()).clicked() {
                    cancel = true;
                }
            });
        });
    if run {
        start(app);
    } else if cancel || !open {
        app.probe.stage = Stage::Idle;
    }
}

/// The story writes, the ones that do not fit marked, and the needs the test cannot meet.
fn write_lines(ui: &mut egui::Ui, mapper: &Mapper, plan: &TestPlan) {
    let names = crate::events::names(mapper);
    ui.label(text::test_writes());
    if plan.to_selected {
        ui.weak(text::test_to_selected());
    }
    if plan.writes.is_empty() {
        ui.weak(text::test_no_writes());
    }
    for need in &plan.writes {
        let line = match (*need, &names) {
            (Need::Trigger { number, on }, Some(names)) => {
                text::need_trigger(&names.trigger(number), on)
            }
            (Need::Var { number, value }, Some(names)) => text::need_var(&names.var(number), value),
            (need, None) => format!("{need:?}"),
        };
        if story_write(*need).is_some() {
            ui.monospace(format!("• {line}"));
        } else {
            ui.colored_label(
                egui::Color32::YELLOW,
                format!("• {line} ({})", text::test_skipped()),
            );
        }
    }
    if !plan.others.is_empty() {
        ui.add_space(4.0);
        ui.colored_label(egui::Color32::YELLOW, text::test_others());
        for other in &plan.others {
            ui.monospace(format!("• {other}"));
        }
    }
}

/// Where the player goes and whether confirm is pressed.
fn place_lines(ui: &mut egui::Ui, plan: &TestPlan) {
    ui.add_space(4.0);
    match &plan.place {
        Some(place) => {
            ui.label(text::test_place());
            ui.monospace(place);
        }
        None => {
            ui.weak(text::test_no_place());
        }
    }
    if plan.press {
        ui.label(text::test_press());
    }
}

/// A need as the link's write, when its number and value fit.
pub(super) fn story_write(need: Need) -> Option<StoryWrite> {
    match need {
        Need::Trigger { number, on } => Some(StoryWrite::Trigger {
            number: u32::try_from(number).ok()?,
            on,
        }),
        Need::Var { number, value } => Some(StoryWrite::Variable {
            number: u32::try_from(number).ok()?,
            value: u8::try_from(value).ok()?,
        }),
    }
}
