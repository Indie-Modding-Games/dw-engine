//! The status bar: the target, the map and its state, and the last message.

use super::*;

pub fn status_bar(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::bottom("status").show(ui, |ui| {
        ui.horizontal(|ui| {
            if let Some(map) = &app.mapper.map {
                if map.is_dirty() {
                    ui.colored_label(
                        egui::Color32::YELLOW,
                        format!("* {} ({})", map.document.id, text::dirty()),
                    );
                } else {
                    ui.label(&map.document.id);
                }
                ui.separator();
            }
            let target = app.mapper.current_target().map_or_else(
                || "—".to_owned(),
                |target| format!("{} ({})", target.id, target_kind(target.kind)),
            );
            ui.label(format!("{}: {target}", text::target()));
            ui.separator();
            if app.live.is_linked() {
                let summary = app.live.summary();
                if app.live.is_connected() {
                    ui.label(summary);
                } else {
                    ui.colored_label(egui::Color32::YELLOW, summary);
                }
                ui.separator();
            }
            message_line(app, ui);
        });
    });
}

/// The last message, or the content and its packs.
fn message_line(app: &MapperApp, ui: &mut egui::Ui) {
    match app.mapper.messages.last() {
        Some(Message::Error(message)) => {
            ui.colored_label(egui::Color32::LIGHT_RED, message);
        }
        Some(Message::Info(message)) => {
            ui.label(message);
        }
        None => {
            if let Some(content) = &app.mapper.content {
                let packs: Vec<_> = content
                    .vfs()
                    .packs()
                    .iter()
                    .map(|pack| pack.id().to_owned())
                    .collect();
                ui.label(format!(
                    "{} · {}",
                    content.folders.content.display(),
                    packs.join(" < ")
                ));
            }
        }
    }
}
