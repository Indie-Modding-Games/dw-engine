//! The graph's canvas: the view's frame, zoom and focus, and the scene drawn into it.

use super::*;

/// A link under the pointer: its edges and how far the pointer is.
pub(super) type HoveredLink<'a> = (Vec<&'a WorldEdge>, f32);

/// The graph's screen places this frame, with a map being dragged where it is now.
pub(super) struct Scene<'a> {
    pub(super) graph: &'a WorldGraph,
    pub(super) layout: &'a BTreeMap<String, glam::Vec2>,
    frame: Frame,
    moving: Option<(String, glam::Vec2)>,
    pub(super) hidden: BTreeSet<i32>,
}

impl Scene<'_> {
    pub(super) fn place(&self, id: &str) -> Option<Pos2> {
        if let Some((moving, to)) = &self.moving
            && moving == id
        {
            return Some(self.frame.to_screen(*to));
        }
        self.layout
            .get(id)
            .map(|point| self.frame.to_screen(*point))
    }

    pub(super) fn node_at(&self, pos: Pos2) -> Option<String> {
        self.graph
            .nodes
            .iter()
            .filter(|node| !self.hidden.contains(&node.area_index))
            .filter_map(|node| Some((node, self.place(&node.id)?.distance(pos))))
            .filter(|(_, distance)| *distance <= NODE_RADIUS + 3.0)
            .min_by(|a, b| a.1.total_cmp(&b.1))
            .map(|(node, _)| node.id.clone())
    }
}

impl WorldUi {
    fn frame(&self, rect: Rect) -> Frame {
        Frame {
            centre: rect.center(),
            pan: self.pan,
            zoom: self.zoom,
        }
    }

    fn fit_layout(&mut self, layout: &BTreeMap<String, glam::Vec2>, rect: Rect) {
        if !self.fit || layout.is_empty() {
            return;
        }
        let (min, max) = layout.values().fold(
            (
                glam::Vec2::splat(f32::INFINITY),
                glam::Vec2::splat(f32::NEG_INFINITY),
            ),
            |(min, max), place| (min.min(*place), max.max(*place)),
        );
        let size = (max - min).max(glam::Vec2::splat(1.0));
        self.zoom = ((rect.width() - 80.0) / size.x)
            .min((rect.height() - 80.0) / size.y)
            .clamp(0.05, 4.0);
        let middle = (min + max) / 2.0;
        self.pan = -Vec2::new(middle.x, middle.y) * self.zoom;
        self.fit = false;
    }

    fn take_focus(&mut self, layout: &BTreeMap<String, glam::Vec2>) {
        let Some(map) = self.focus.take() else {
            return;
        };
        if let Some(place) = layout.get(&map) {
            self.zoom = FOCUS_ZOOM;
            self.pan = -Vec2::new(place.x, place.y) * self.zoom;
            self.fit = false;
            self.selected = Some(map);
        } else if layout.is_empty() {
            self.focus = Some(map);
        }
    }

    /// Zooms around the cursor with the wheel or a pinch.
    fn zoom_at_pointer(&mut self, ui: &egui::Ui, response: &egui::Response) {
        let Some(pointer) = response.hover_pos() else {
            return;
        };
        let (scroll, pinch) = ui.input(|input| (input.smooth_scroll_delta.y, input.zoom_delta()));
        let factor = pinch * (scroll * WHEEL_ZOOM).exp();
        if (factor - 1.0).abs() <= 1e-4 {
            return;
        }
        let frame = self.frame(response.rect);
        let before = frame.to_graph(pointer);
        self.zoom = (self.zoom * factor).clamp(0.05, 8.0);
        let after = Frame {
            zoom: self.zoom,
            ..frame
        }
        .to_screen(before);
        self.pan += pointer - after;
    }
}

pub(super) fn canvas(app: &mut MapperApp, ui: &mut egui::Ui) {
    let (response, painter) =
        ui.allocate_painter(ui.available_size(), egui::Sense::click_and_drag());
    let rect = response.rect;
    let painter = painter.with_clip_rect(rect);
    painter.rect_filled(rect, 0.0, Color32::from_gray(22));

    let layout = &app.mapper.world.layout;
    let world = &mut app.world_ui;
    world.fit_layout(layout, rect);
    world.take_focus(layout);
    world.zoom_at_pointer(ui, &response);
    let scene = Scene {
        graph: &app.mapper.world.graph,
        layout,
        frame: world.frame(rect),
        moving: world.moving.clone(),
        hidden: world.hidden_areas.clone(),
    };
    let pointer = response.hover_pos();
    let hovered_node = pointer.and_then(|pos| scene.node_at(pos));
    scene.draw_areas(&painter, world.zoom);

    let current = app.live.game_map().map(str::to_owned);
    let trail: BTreeSet<(String, String)> = app
        .mapper
        .world
        .trail
        .steps()
        .map(|(a, b)| (a.to_owned(), b.to_owned()))
        .collect();
    let link_pointer = pointer.filter(|_| hovered_node.is_none());
    let hovered_link = scene.draw_links(&painter, world, &trail, link_pointer);
    scene.draw_nodes(
        &painter,
        rect,
        world,
        current.as_deref(),
        hovered_node.as_deref(),
    );
    if let (Some(from), Some(pointer)) = (
        world.linking.as_deref().and_then(|id| scene.place(id)),
        pointer,
    ) {
        painter.line_segment(
            [from, pointer],
            Stroke::new(2.0, Color32::from_rgb(90, 220, 250)),
        );
    }
    scene.tooltip(
        world,
        &response,
        hovered_node.as_deref(),
        hovered_link.as_ref(),
    );

    let mut actions: Vec<Action> = scene.drag(world, ui, &response).into_iter().collect();
    clicks(world, &response, hovered_node, hovered_link, &mut actions);
    for action in actions {
        app.apply(action);
    }
}
