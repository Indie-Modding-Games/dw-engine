//! The details panel: the map shown, what the cursor is over and the last event.

use super::*;

pub fn details(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::right("details")
        .resizable(true)
        .default_size(290.0)
        .show(ui, |ui| {
            egui::ScrollArea::vertical().show(ui, |ui| {
                crate::inspector::show(app, ui);
                ui.separator();
                crate::events::panel(app, ui);
                ui.separator();
                map_details(app, ui);
                ui.separator();
                hover_details(app, ui);
                ui.separator();
                live_details(app, ui);
            });
        });
}

fn map_details(app: &mut MapperApp, ui: &mut egui::Ui) {
    let mut action = None;
    {
        let mapper = &app.mapper;
        let Some(map) = &mapper.map else {
            ui.label(crate::app::status_text(mapper));
            return;
        };
        ui.heading(format!("{} {}", text::map_info(), map.document.id));
        if let (Some(content), Some(entry)) = (&mapper.content, &map.entry) {
            let name = content.table.display_name(entry);
            ui.label(format!("#{} · {name}", entry.index));
        }
        let size = map.background_size();
        ui.label(format!("{} × {} px", size.x, size.y));
        if !map.document.patches.is_empty() {
            ui.label(format!(
                "{}: {}",
                text::patched_by(),
                map.document.patches.join(", ")
            ));
        }

        ui.add_space(6.0);
        ui.strong(text::exits());
        egui::Grid::new("exits").striped(true).show(ui, |ui| {
            for exit in map.overlay.exits.iter().filter(|exit| exit.is_used()) {
                ui.monospace(exit.exit.to_string());
                let label = ui.monospace(crate::canvas::exit_label(exit.exit, &exit.target));
                if let Some(patch) = map.document.exit_patch(exit.exit) {
                    label.on_hover_text(format!("{} {}", text::exit_patched_by(), patch.pack));
                }
                if exit.cell_count == 0 {
                    ui.weak(text::no_trigger_cells());
                } else if exit.target.destination().is_some() && ui.button(text::go()).clicked() {
                    action = Some(Action::FollowExit(exit.exit));
                } else {
                    ui.label("");
                }
                ui.end_row();
            }
        });

        ui.add_space(6.0);
        ui.strong(text::npcs());
        egui::Grid::new("npcs").striped(true).show(ui, |ui| {
            for (npc, record) in map.overlay.npcs.iter().zip(&map.document.npcs) {
                ui.monospace(format!("N{}", npc.slot));
                ui.label(format!(
                    "t{} s{} ({}, {}, {})",
                    npc.type_id,
                    npc.script_id,
                    record.position.x,
                    record.position.y,
                    record.position.z
                ));
                ui.end_row();
            }
        });
    }
    if let Some(action) = action {
        app.apply(action);
    }
}

fn hover_details(app: &mut MapperApp, ui: &mut egui::Ui) {
    ui.strong(text::hover());
    last_event(app, ui);
    let Some(hover) = app.mapper.hover else {
        ui.weak("—");
        return;
    };
    let kind = match hover.kind {
        CellKind::Free => text::kind_free().to_owned(),
        CellKind::Blocked => text::kind_blocked().to_owned(),
        CellKind::Trigger(_) => hover.band.map(text::band_name).unwrap_or_default(),
    };
    egui::Grid::new("hover").show(ui, |ui| {
        ui.label(text::cell());
        ui.monospace(format!("{}, {}", hover.cell.column, hover.cell.row));
        ui.end_row();
        ui.label(text::value());
        ui.monospace(format!("{} ({kind})", hover.value));
        ui.end_row();
        ui.label(text::world());
        ui.monospace(format!("{:.0}, {:.0}", hover.world.x, hover.world.z));
        ui.end_row();
        let original = hover.original();
        ui.label(text::original());
        ui.monospace(format!("{:.0}, {:.0}", original.x, original.z));
        ui.end_row();
    });
}

/// The event of the last trigger cell under the cursor (it stays while the cursor goes to the
/// button), with a button that opens its section.
fn last_event(app: &mut MapperApp, ui: &mut egui::Ui) {
    let Some((script, section, kind)) = app.last_event else {
        return;
    };
    let still_there = app
        .mapper
        .events()
        .iter()
        .any(|event| (event.script, event.section, event.kind) == (script, section, kind));
    if !still_there {
        return;
    }
    let mut open = false;
    ui.horizontal_wrapped(|ui| {
        ui.label(format!(
            "{}: {} · {}",
            text::hover_event(),
            text::event_kind(kind),
            text::section_name(script, section)
        ))
        .on_hover_text(text::last_event_hint());
        open = ui.button(text::open_section()).clicked();
    });
    if open {
        app.apply(Action::OpenSection { script, section });
    }
}
