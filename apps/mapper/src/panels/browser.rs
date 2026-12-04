//! The map browser: every map of the content by area, with a filter.

use super::*;

pub fn browser(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::left("browser")
        .resizable(true)
        .default_size(230.0)
        .show(ui, |ui| {
            ui.heading(text::maps());
            let mut filter = app.mapper.filter.clone();
            let response =
                ui.add(egui::TextEdit::singleline(&mut filter).hint_text(text::filter_hint()));
            if std::mem::take(&mut app.focus_filter) {
                response.request_focus();
            }
            if response.changed() {
                app.apply(Action::SetFilter(filter));
            }
            ui.horizontal(|ui| {
                ui.label(text::group_by());
                for (group_by, label) in [
                    (GroupBy::LoadingName, text::group_by_name()),
                    (GroupBy::Prefix, text::group_by_prefix()),
                ] {
                    if ui
                        .selectable_label(app.mapper.group_by == group_by, label)
                        .clicked()
                    {
                        app.apply(Action::SetGroupBy(group_by));
                    }
                }
            });
            ui.separator();
            let shown = app.mapper.map.as_ref().map(|map| map.document.id.clone());
            let filtering = !app.mapper.filter.trim().is_empty();
            // Once per map shown: open its group and scroll to it.
            let reveal = shown.is_some() && shown != app.revealed_map;
            let mut revealed = false;
            let mut open = None;
            egui::ScrollArea::vertical().show(ui, |ui| {
                for group in app.mapper.groups() {
                    let has_shown = group.maps.iter().any(|map| Some(&map.id) == shown.as_ref());
                    let force_open = filtering || (reveal && has_shown);
                    egui::CollapsingHeader::new(format!("{} ({})", group.title, group.maps.len()))
                        .id_salt(&group.title)
                        .open(force_open.then_some(true))
                        .show(ui, |ui| {
                            for map in &group.maps {
                                let selected = Some(&map.id) == shown.as_ref();
                                let response = ui.selectable_label(selected, &map.id);
                                if selected && reveal {
                                    response.scroll_to_me(Some(egui::Align::Center));
                                    revealed = true;
                                }
                                if response.clicked() {
                                    open = Some(map.id.clone());
                                }
                            }
                        });
                }
            });
            // Until its label is drawn: the group may take a frame to open.
            if revealed || !reveal || filtering {
                app.revealed_map = shown;
            }
            if let Some(id) = open {
                app.apply(Action::OpenMap(id));
            }
        });
}
