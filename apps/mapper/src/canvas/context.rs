//! The canvas's right-click menu and the point it was opened on.

use super::*;

/// Where the canvas's menu was opened: the ground point, the canvas point, the exit whose
/// trigger cell it is and the event that runs the cell (script, section).
#[derive(Clone, Copy, Debug)]
pub struct ContextPoint {
    pub world: glam::Vec3,
    pub canvas: Vec2,
    pub exit: Option<i32>,
    pub event: Option<(u16, u16)>,
}

pub(super) fn context_point(mapper: &Mapper) -> Option<ContextPoint> {
    let hover = mapper.hover?;
    let exit = mapper
        .map
        .as_ref()
        .and_then(|map| map.overlay.exit_at(hover.value, &mapper.bands))
        .map(|mark| mark.exit);
    let event =
        crate::events::event_at(mapper, hover.cell).map(|event| (event.script, event.section));
    Some(ContextPoint {
        world: hover.world,
        canvas: mapper.view.to_canvas(hover.background),
        exit,
        event,
    })
}

/// The canvas's menu: add an NPC on the point, open the section of the event under it, and while
/// a game shows the map, put the player on the point or test the exit under it.
pub(super) fn context_menu(app: &MapperApp, response: &egui::Response) -> Option<Action> {
    let point = app.context_point?;
    app.mapper.map.as_ref()?;
    let mut action = None;
    response.context_menu(|ui| {
        if ui.button(text::add_npc_here()).clicked() {
            action = Some(Action::AddNpc(Some(point.canvas)));
            ui.close();
        }
        if let Some((script, section)) = point.event
            && ui
                .button(format!("{} {section:#04x}", text::open_section()))
                .clicked()
        {
            action = Some(Action::OpenSection { script, section });
            ui.close();
        }
        if app.mapper.timeline.shown && app.mapper.section.is_some() {
            ui.separator();
            for kind in [NewCue::Walk, NewCue::Turn, NewCue::CameraTo] {
                if ui.button(kind.label()).clicked() {
                    action = Some(Action::AddCue {
                        kind,
                        at: Some(point.canvas),
                    });
                    ui.close();
                }
            }
        }
        live_items(app, ui, point);
    });
    action
}

/// The menu's items while a game shows the map.
fn live_items(app: &MapperApp, ui: &mut egui::Ui, point: ContextPoint) {
    let Some(view) = app.live.shows(&app.mapper) else {
        return;
    };
    let rotation = view
        .player
        .map_or(0, |player| mapper_core::live::rotation_of_yaw(player.yaw));
    ui.separator();
    if ui.button(text::live_place_here()).clicked() {
        let at = mapper_core::live::place_player(point.world, rotation);
        app.live.place(at, false);
        ui.close();
    }
    if let Some(exit) = point.exit {
        // The centre of the cell clicked, which has the exit's trigger.
        let cell = world::cell_center(world::cell_at(point.world));
        if ui
            .button(format!("{} {exit}", text::live_test_exit()))
            .on_hover_text(text::live_test_exit_hint())
            .clicked()
        {
            app.live
                .place(mapper_core::live::place_player(cell, rotation), true);
            ui.close();
        }
        if let Some(at) = app.mapper.place_at_arrival(exit)
            && ui
                .button(format!("{} {exit}", text::live_to_arrival()))
                .clicked()
        {
            app.live.place(at, false);
            ui.close();
        }
    }
}
