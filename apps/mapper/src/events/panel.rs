//! The events panel: each event of the map shown with its section, marks and map changes.

use super::*;

/// Whether an event's row matches the panel's filter (kind, script or section).
pub(super) fn matches_filter(filter: &str, event: &Event) -> bool {
    let filter = filter.trim().to_lowercase();
    if filter.is_empty() {
        return true;
    }
    let words = format!(
        "{} {} {:#04x} {}",
        text::event_kind(event.kind).to_lowercase(),
        event.script,
        event.section,
        event.section
    );
    words.contains(&filter)
}

/// The events panel: each event of the map shown with its section, marks and map changes.
pub fn panel(app: &mut MapperApp, ui: &mut egui::Ui) {
    let count = app.mapper.events().len();
    let mut open = None;
    let mut test = None;
    egui::CollapsingHeader::new(format!("{} ({count})", text::events()))
        .id_salt("events")
        .default_open(true)
        .show(ui, |ui| {
            ui.add(
                egui::TextEdit::singleline(&mut app.events_filter)
                    .hint_text(text::events_filter_hint()),
            );
            if count == 0 {
                ui.weak(text::events_none());
                return;
            }
            let connected = app.live.is_connected();
            let shown = app.mapper.section.as_ref();
            egui::Grid::new("events")
                .striped(true)
                .num_columns(3)
                .show(ui, |ui| {
                    for (index, event) in app.mapper.events().iter().enumerate() {
                        if !matches_filter(&app.events_filter, event) {
                            continue;
                        }
                        let chosen = shown.is_some_and(|open| {
                            open.script == event.script && open.section == event.section
                        });
                        let (opened, tested) = event_row(ui, event, chosen, connected);
                        open = open.or(opened.then_some(index));
                        test = test.or(tested.then_some(index));
                    }
                });
        });
    if let Some(event) = open.and_then(|index| app.mapper.events().get(index).cloned()) {
        open_event(app, &event);
    }
    if let Some(event) = test.and_then(|index| app.mapper.events().get(index).cloned()) {
        crate::probe::ask(app, &event);
    }
}

/// An event's row: its section (a click opens it), its map changes and its test button; returns
/// whether it was opened and whether tested.
fn event_row(ui: &mut egui::Ui, event: &Event, chosen: bool, connected: bool) -> (bool, bool) {
    let mut line = format!(
        "{} · {}:{}",
        text::event_kind(event.kind),
        event.script,
        section_tag(event)
    );
    if !event.exists {
        line.push_str(" · ");
        line.push_str(text::section_missing());
    }
    let mut label = egui::RichText::new(line);
    if !event.exists {
        label = label.color(colors::MISSING);
    }
    let mut hint = text::event_open_hint().to_owned();
    if let Some(patch) = &event.patched_by {
        hint = format!("{} {patch}\n{hint}", text::event_patched());
    }
    if !event.exists {
        hint = format!("{}\n{hint}", text::event_missing());
    }
    let opened = ui
        .selectable_label(chosen, label)
        .on_hover_text(hint)
        .clicked();
    if event.jumps.is_empty() {
        ui.label("");
    } else {
        let jumps: Vec<String> = event.jumps.iter().map(text::jump_label).collect();
        ui.weak(text::jump_count(event.jumps.len()))
            .on_hover_text(jumps.join("\n"));
    }
    let tested = ui
        .add_enabled(connected, egui::Button::new(text::test_event()).small())
        .on_hover_text(text::test_event_hint())
        .on_disabled_hover_text(text::test_event_offline())
        .clicked();
    ui.end_row();
    (opened, tested)
}
