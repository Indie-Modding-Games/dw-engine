//! What the pointer does on the graph: tooltips, dragging maps and links, and clicks.

use super::*;

impl Scene<'_> {
    pub(super) fn tooltip(
        &self,
        world: &WorldUi,
        response: &egui::Response,
        hovered_node: Option<&str>,
        hovered_link: Option<&HoveredLink>,
    ) {
        if let Some(id) = hovered_node
            && let Some(node) = self.graph.node(id)
            && world.moving.is_none()
        {
            let mut lines = vec![
                node.label(),
                format!("{}: {}", text::world_area(), node.area),
            ];
            lines.extend(self.graph.checks_of(id).map(|check| check.message()));
            lines.push(text::world_node_hint().to_owned());
            response.clone().on_hover_text(lines.join("\n"));
        } else if let Some((edges, _)) = hovered_link {
            response.clone().on_hover_text(format!(
                "{}\n{}",
                edge_tooltip(edges),
                text::world_edge_hint()
            ));
        }
    }

    /// Moves a dragged map, pans on empty space, or drags a link to another map; a map dropped
    /// at a new place is returned as its move.
    pub(super) fn drag(
        &self,
        world: &mut WorldUi,
        ui: &egui::Ui,
        response: &egui::Response,
    ) -> Option<Action> {
        let linking_button = ui.input(|input| {
            input.pointer.secondary_down()
                || (input.pointer.primary_down() && input.modifiers.shift)
        });
        let pressed_node = response
            .interact_pointer_pos()
            .and_then(|pos| self.node_at(pos));
        let origin_node = ui
            .input(|input| input.pointer.press_origin())
            .and_then(|pos| self.node_at(pos));
        if response.drag_started() {
            match origin_node {
                Some(id) if linking_button => world.linking = Some(id),
                Some(id) => {
                    let at = self.layout.get(&id).copied().unwrap_or_default();
                    world.moving = Some((id, at));
                }
                None => {}
            }
        }
        if response.dragged() {
            let delta = response.drag_delta();
            if let Some((_, at)) = &mut world.moving {
                *at += glam::Vec2::new(delta.x, delta.y) / world.zoom;
            } else if world.linking.is_none() {
                world.pan += delta;
            }
        }
        if !response.drag_stopped() {
            return None;
        }
        if let Some(from) = world.linking.take()
            && let Some(to) = pressed_node
        {
            world.connect = Some(ConnectForm {
                exit: free_exit(self.graph, &from),
                to_exit: free_exit(self.graph, &to),
                from,
                to,
                back: true,
            });
        }
        world
            .moving
            .take()
            .map(|(id, to)| Action::MoveWorldNode { id, to })
    }
}

/// A double click opens a map; a click picks it, or opens a clicked link's source at its exit
/// or script section.
pub(super) fn clicks(
    world: &mut WorldUi,
    response: &egui::Response,
    hovered_node: Option<String>,
    hovered_link: Option<HoveredLink>,
    actions: &mut Vec<Action>,
) {
    if response.double_clicked()
        && let Some(id) = hovered_node
    {
        world.shown = false;
        actions.push(Action::OpenMap(id));
        return;
    }
    if !response.clicked() {
        return;
    }
    world.selected = hovered_node.clone();
    if hovered_node.is_some() {
        return;
    }
    let Some(edge) = hovered_link.and_then(|(edges, _)| edges.first().map(|edge| (*edge).clone()))
    else {
        return;
    };
    world.shown = false;
    actions.push(Action::OpenMap(edge.from.clone()));
    match edge.kind {
        EdgeKind::Exit { exit } => {
            actions.push(Action::Select(Some(Selection::Exit(exit))));
            actions.push(Action::CenterSelection);
        }
        EdgeKind::Script {
            script, section, ..
        } => actions.push(Action::OpenSection { script, section }),
    }
}
