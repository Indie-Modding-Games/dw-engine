//! The window that connects two maps' exits.

use super::*;

/// The first exit of a map that leads nowhere, or 0.
pub(super) fn free_exit(graph: &mapper_core::WorldGraph, map: &str) -> i32 {
    let exits = graph.node(map).map_or(0, |node| node.exits) as i32;
    (0..exits)
        .find(|&exit| {
            !graph
                .edges
                .iter()
                .any(|edge| edge.from == map && edge.exit() == Some(exit))
        })
        .unwrap_or(0)
}

/// Where an exit leads now, for the connect window.
fn exit_label(graph: &mapper_core::WorldGraph, map: &str, exit: i32) -> String {
    graph
        .edges
        .iter()
        .find(|edge| edge.from == map && edge.exit() == Some(exit))
        .map_or_else(
            || format!("{exit} ({})", text::target_map_none()),
            |edge| format!("{exit} → {}:{}", edge.to, edge.to_exit),
        )
}

/// The window that connects two maps' exits.
pub fn connect_window(app: &mut MapperApp, ctx: &egui::Context) {
    let Some(form) = &mut app.world_ui.connect else {
        return;
    };
    let graph = &app.mapper.world.graph;
    let mut open = true;
    let mut done = None;
    egui::Window::new(text::world_connect_title())
        .open(&mut open)
        .collapsible(false)
        .resizable(false)
        .show(ctx, |ui| {
            egui::Grid::new("connect").num_columns(2).show(ui, |ui| {
                for (label, map, exit) in [
                    (text::world_connect_from(), &form.from, &mut form.exit),
                    (text::world_connect_to(), &form.to, &mut form.to_exit),
                ] {
                    ui.label(format!("{label} {map}"));
                    let exits = graph.node(map).map_or(0, |node| node.exits) as i32;
                    egui::ComboBox::from_id_salt(label)
                        .selected_text(exit_label(graph, map, *exit))
                        .show_ui(ui, |ui| {
                            for choice in 0..exits {
                                ui.selectable_value(exit, choice, exit_label(graph, map, choice));
                            }
                        });
                    ui.end_row();
                }
            });
            ui.checkbox(&mut form.back, text::world_connect_back());
            ui.add(egui::Label::new(egui::RichText::new(text::world_connect_help()).weak()).wrap());
            ui.horizontal(|ui| {
                if ui.button(text::world_connect()).clicked() {
                    done = Some(true);
                }
                if ui.button(text::unsaved_cancel()).clicked() {
                    done = Some(false);
                }
            });
        });
    if !open {
        done = Some(false);
    }
    if let Some(connect) = done {
        let form = app.world_ui.connect.take().expect("the form is open");
        if connect {
            app.apply(Action::Connect(Connect {
                from: form.from,
                exit: form.exit,
                to: form.to,
                to_exit: form.to_exit,
                back: form.back,
            }));
        }
    }
}
