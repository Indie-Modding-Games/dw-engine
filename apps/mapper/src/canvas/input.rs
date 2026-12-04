//! What the pointer does on the canvas: pan, zoom, hover and the tool's gesture.

use super::*;

/// Pans with the right or middle button, runs the tool's gesture, zooms around the pointer,
/// keeps what is hovered and where the menu opens, and fits the map on a double click.
pub(super) fn handle_input(app: &mut MapperApp, ui: &egui::Ui, response: &egui::Response) {
    let origin = response.rect.min;
    let to_local = |pos: Pos2| Vec2::new(pos.x - origin.x, pos.y - origin.y);
    if response.dragged_by(PointerButton::Secondary) || response.dragged_by(PointerButton::Middle) {
        let delta = response.drag_delta();
        app.apply(Action::Pan(Vec2::new(delta.x, delta.y)));
    }
    pointer_gesture(app, ui, response);
    if let Some(pointer) = response.hover_pos() {
        let (scroll, pinch) = ui.input(|input| (input.smooth_scroll_delta.y, input.zoom_delta()));
        let factor = pinch * (scroll * WHEEL_ZOOM).exp();
        if (factor - 1.0).abs() > 1e-4 {
            app.apply(Action::Zoom {
                factor,
                anchor: to_local(pointer),
            });
        }
    }
    app.apply(Action::Hover(response.hover_pos().map(to_local)));
    if response.secondary_clicked() {
        app.context_point = context_point(&app.mapper);
    }
    remember_event(app);
    if response.double_clicked() && app.mapper.tool == Tool::Select {
        app.apply(Action::FitView);
    }
}

/// Keeps the event under the cursor for the hover panel, which the cursor reaches after leaving
/// the canvas.
fn remember_event(app: &mut MapperApp) {
    let Some(hover) = app.mapper.hover else {
        return;
    };
    if let Some(event) = crate::events::event_at(&app.mapper, hover.cell) {
        app.last_event = Some((event.script, event.section, event.kind));
    }
}

/// The primary button's gesture, sent to the model: pressed, moved while held, released.
fn pointer_gesture(app: &mut MapperApp, ui: &egui::Ui, response: &egui::Response) {
    let origin = response.rect.min;
    let (pressed, released, moving, latest, keys) = ui.input(|input| {
        (
            input.pointer.primary_pressed(),
            input.pointer.primary_released(),
            // Moved this frame (`is_moving` reads the velocity, which a jump of the pointer
            // between two frames does not give).
            input.pointer.delta() != egui::Vec2::ZERO,
            input.pointer.latest_pos(),
            input.modifiers,
        )
    });
    let Some(latest) = latest else { return };
    let at = Vec2::new(latest.x - origin.x, latest.y - origin.y);
    if pressed && response.hovered() {
        app.pointer_held = true;
        let modifiers = Modifiers {
            shift: keys.shift,
            alt: keys.alt,
            ctrl: keys.command,
        };
        app.apply(Action::PointerDown { at, modifiers });
    } else if app.pointer_held && moving {
        app.apply(Action::PointerMove(at));
    }
    if released && app.pointer_held {
        app.pointer_held = false;
        app.apply(Action::PointerUp);
    }
}
