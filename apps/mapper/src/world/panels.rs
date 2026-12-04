//! The toolbar and the checks list around the graph.

use super::*;

/// Search, filters and layout buttons over the graph.
pub(super) fn toolbar(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::top("world_tools").show(ui, |ui| {
        ui.horizontal_wrapped(|ui| {
            let world = &mut app.world_ui;
            let response = ui.add(
                egui::TextEdit::singleline(&mut world.search)
                    .hint_text(text::world_search_hint())
                    .desired_width(180.0),
            );
            if response.lost_focus() && ui.input(|input| input.key_pressed(egui::Key::Enter)) {
                let query = world.search.trim().to_lowercase();
                if let Some(node) = app
                    .mapper
                    .world
                    .graph
                    .nodes
                    .iter()
                    .find(|node| matches(node, &query))
                {
                    world.selected = Some(node.id.clone());
                    if let Some(place) = app.mapper.world.layout.get(&node.id) {
                        world.pan = -Vec2::new(place.x, place.y) * world.zoom;
                    }
                }
            }
            ui.checkbox(&mut world.show_exits, text::world_exits());
            ui.checkbox(&mut world.show_scripts, text::world_script_warps());
            let areas = app.mapper.world.graph.areas();
            ui.menu_button(text::world_areas(), |ui| area_menu(ui, world, &areas));
            if ui.button(text::fit_view()).clicked() {
                world.fit = true;
            }
            let mut reset = false;
            if ui
                .button(text::world_relayout())
                .on_hover_text(text::world_relayout_hint())
                .clicked()
            {
                reset = true;
                world.fit = true;
            }
            let graph = &app.mapper.world.graph;
            ui.separator();
            ui.weak(text::world_stats(
                graph.nodes.len(),
                graph.edges.iter().filter(|edge| edge.is_exit()).count(),
                graph.edges.iter().filter(|edge| !edge.is_exit()).count(),
            ));
            if reset {
                app.apply(Action::ResetWorldLayout);
            }
        });
    });
}

/// Every area with its map count, to show or hide it.
fn area_menu(ui: &mut egui::Ui, world: &mut WorldUi, areas: &BTreeMap<i32, (String, Vec<&str>)>) {
    ui.horizontal(|ui| {
        if ui.button(text::world_all()).clicked() {
            world.hidden_areas.clear();
        }
        if ui.button(text::world_none()).clicked() {
            world.hidden_areas = areas.keys().copied().collect();
        }
    });
    egui::ScrollArea::vertical()
        .max_height(420.0)
        .show(ui, |ui| {
            for (area, (name, maps)) in areas {
                let mut shown = !world.hidden_areas.contains(area);
                let label = egui::RichText::new(format!("{name} ({})", maps.len()))
                    .color(area_color(*area));
                if ui.checkbox(&mut shown, label).changed() {
                    if shown {
                        world.hidden_areas.remove(area);
                    } else {
                        world.hidden_areas.insert(*area);
                    }
                }
            }
        });
}

pub(super) fn matches(node: &mapper_core::WorldNode, query: &str) -> bool {
    !query.is_empty()
        && (node.id.contains(query)
            || node.area.to_lowercase().contains(query)
            || node
                .title
                .as_ref()
                .is_some_and(|title| title.to_lowercase().contains(query)))
}

/// The checks of the graph, by severity; a click centres the map.
pub(super) fn checks_panel(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::right("world_checks")
        .default_size(320.0)
        .show(ui, |ui| {
            let graph = &app.mapper.world.graph;
            let world = &mut app.world_ui;
            ui.heading(text::world_checks());
            let count = |severity| {
                graph
                    .checks
                    .iter()
                    .filter(|check| check.severity == severity)
                    .count()
            };
            ui.horizontal_wrapped(|ui| {
                for (shown, severity, label) in [
                    (
                        &mut world.show_errors,
                        Severity::Error,
                        text::world_errors(),
                    ),
                    (
                        &mut world.show_warnings,
                        Severity::Warning,
                        text::world_warnings(),
                    ),
                    (&mut world.show_notes, Severity::Info, text::world_notes()),
                ] {
                    let label = egui::RichText::new(format!("{label} ({})", count(severity)))
                        .color(severity_color(severity));
                    ui.checkbox(shown, label);
                }
            });
            if graph.checks.is_empty() {
                ui.weak(text::world_no_checks());
            }
            ui.separator();
            let mut centre = None;
            egui::ScrollArea::vertical().show(ui, |ui| {
                for check in &graph.checks {
                    let shown = match check.severity {
                        Severity::Error => world.show_errors,
                        Severity::Warning => world.show_warnings,
                        Severity::Info => world.show_notes,
                    };
                    if !shown {
                        continue;
                    }
                    let label =
                        egui::RichText::new(check.message()).color(severity_color(check.severity));
                    if ui
                        .add(egui::Label::new(label).sense(egui::Sense::click()).wrap())
                        .on_hover_text(text::world_check_hint())
                        .clicked()
                    {
                        centre = Some(check.map.clone());
                    }
                }
            });
            if let Some(map) = centre {
                if let Some(place) = app.mapper.world.layout.get(&map) {
                    world.pan = -Vec2::new(place.x, place.y) * world.zoom;
                }
                world.selected = Some(map);
            }
        });
}
