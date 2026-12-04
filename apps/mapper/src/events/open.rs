//! Opening what the layer and the panel point at: an event's section or a map change's map.

use super::*;

/// A click on the canvas with Seleccionar and the layer shown: a map change label opens its
/// map; an event's cell (where nothing was picked) opens its section.
pub fn click(app: &mut MapperApp, response: &egui::Response, hits: &[JumpHit]) {
    if app.mapper.tool != Tool::Select || !app.mapper.layers.shows(Layer::Events) {
        return;
    }
    let pointer = response.hover_pos();
    if let Some(hit) = pointer.and_then(|at| hits.iter().find(|hit| hit.rect.contains(at))) {
        response.clone().on_hover_text_at_pointer(&hit.tooltip);
        if response.clicked() {
            app.apply(Action::OpenMapAtExit {
                map: hit.map.clone(),
                exit: hit.exit,
            });
        }
        return;
    }
    if !response.clicked() || app.mapper.selection.is_some() {
        return;
    }
    let event = app.mapper.hover.and_then(|hover| {
        let map = app.mapper.map.as_ref()?;
        map.events.at_cell(hover.cell)
    });
    if let Some(event) = event {
        let (script, section) = (event.script, event.section);
        app.apply(Action::OpenSection { script, section });
    }
}

/// The event that runs a cell of the map shown.
pub fn event_at(mapper: &Mapper, cell: Cell) -> Option<&Event> {
    mapper.map.as_ref()?.events.at_cell(cell)
}

/// Centres the view on a point of the background.
fn center_on(app: &mut MapperApp, background: Vec2) {
    let view = app.mapper.view;
    let delta = view.canvas * 0.5 - view.to_canvas(background);
    app.apply(Action::Pan(delta));
}

/// Opens an event's section and shows where it runs.
pub fn open_event(app: &mut MapperApp, event: &Event) {
    app.apply(Action::OpenSection {
        script: event.script,
        section: event.section,
    });
    match event.kind {
        EventKind::Talk { slot } => {
            app.apply(Action::Select(Some(Selection::Npc(slot))));
            app.apply(Action::CenterSelection);
        }
        EventKind::Step | EventKind::Confirm => {
            let point = app.mapper.map.as_ref().and_then(|map| {
                let cell = event.centre_cell()?;
                project(map, world::cell_center(cell))
            });
            if let Some(point) = point {
                center_on(app, point);
            }
        }
        EventKind::MapEntry | EventKind::MapLoaded => {}
    }
}
