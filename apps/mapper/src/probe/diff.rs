//! What a test changed in the story, and its lines in the story panel.

use super::*;

/// What a test changed in the story.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct StoryDiff {
    /// The triggers that changed, with whether they are on now.
    pub triggers: Vec<(u32, bool)>,
    /// The variables that changed: before and after.
    pub variables: Vec<(u32, i64, i64)>,
    /// The event tested, said.
    pub event: String,
}

impl StoryDiff {
    pub(super) fn between(before: &Snapshot, after: &Snapshot) -> Self {
        let mut triggers: Vec<(u32, bool)> = after
            .triggers
            .iter()
            .filter(|trigger| !before.triggers.contains(trigger))
            .map(|&trigger| (trigger, true))
            .chain(
                before
                    .triggers
                    .iter()
                    .filter(|trigger| !after.triggers.contains(trigger))
                    .map(|&trigger| (trigger, false)),
            )
            .collect();
        triggers.sort_unstable();
        let value = |list: &[(u32, i64)], number: u32| {
            list.iter()
                .find(|(known, _)| *known == number)
                .map_or(0, |(_, value)| *value)
        };
        let mut numbers: Vec<u32> = before
            .variables
            .iter()
            .chain(&after.variables)
            .map(|(number, _)| *number)
            .collect();
        numbers.sort_unstable();
        numbers.dedup();
        let variables = numbers
            .into_iter()
            .map(|number| {
                (
                    number,
                    value(&before.variables, number),
                    value(&after.variables, number),
                )
            })
            .filter(|(_, before, after)| before != after)
            .collect();
        Self {
            triggers,
            variables,
            event: String::new(),
        }
    }

    pub fn is_empty(&self) -> bool {
        self.triggers.is_empty() && self.variables.is_empty()
    }
}

/// The last test's changes, for the story panel.
pub fn diff_lines(app: &MapperApp, ui: &mut egui::Ui) {
    if app.probe.is_running() {
        ui.colored_label(egui::Color32::YELLOW, text::test_running());
    }
    let Some(diff) = &app.probe.diff else {
        return;
    };
    let names = &app.mapper.story_names;
    ui.add_space(4.0);
    ui.strong(text::test_diff());
    ui.weak(&diff.event);
    if diff.is_empty() {
        ui.weak(text::test_diff_none());
    }
    for &(trigger, on) in &diff.triggers {
        let name = text::named(trigger, names.trigger(trigger));
        let color = if on {
            egui::Color32::LIGHT_GREEN
        } else {
            egui::Color32::LIGHT_RED
        };
        ui.label(
            egui::RichText::new(text::trigger_change(&name, on))
                .monospace()
                .color(color),
        );
    }
    for &(variable, before, after) in &diff.variables {
        let name = text::named(variable, names.variable(variable));
        ui.monospace(text::var_change(&name, before, after));
    }
}
