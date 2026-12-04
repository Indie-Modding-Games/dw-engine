//! Drawing the scene: area boxes, links and map nodes with their badges.

use super::*;

impl<'a> Scene<'a> {
    pub(super) fn draw_areas(&self, painter: &egui::Painter, zoom: f32) {
        for (area, (name, maps)) in self.graph.areas() {
            if self.hidden.contains(&area) {
                continue;
            }
            let points: Vec<Pos2> = maps.iter().filter_map(|map| self.place(map)).collect();
            let Some(first) = points.first() else {
                continue;
            };
            let bounds = points
                .iter()
                .fold(Rect::from_min_max(*first, *first), |bounds, point| {
                    bounds.union(Rect::from_min_max(*point, *point))
                })
                .expand(16.0);
            let color = area_color(area);
            painter.rect_filled(bounds, 8.0, color.gamma_multiply(0.07));
            painter.rect_stroke(
                bounds,
                8.0,
                Stroke::new(1.0, color.gamma_multiply(0.35)),
                egui::StrokeKind::Outside,
            );
            if zoom > 0.25 {
                painter.text(
                    bounds.left_top() + Vec2::new(6.0, 2.0),
                    egui::Align2::LEFT_TOP,
                    name,
                    egui::FontId::proportional(12.0),
                    color.gamma_multiply(0.8),
                );
            }
        }
    }

    /// Draws the shown links and returns the one closest under the pointer, if any.
    pub(super) fn draw_links(
        &self,
        painter: &egui::Painter,
        world: &WorldUi,
        trail: &BTreeSet<(String, String)>,
        pointer: Option<Pos2>,
    ) -> Option<HoveredLink<'a>> {
        let graph = self.graph;
        let area_of = |id: &str| graph.node(id).map(|node| node.area_index);
        let shown = graph
            .edges
            .iter()
            .filter(|edge| edge_shown(world, area_of, edge));
        let mut hovered: Option<HoveredLink<'a>> = None;
        for link in links(shown) {
            let (Some(a), Some(b)) = (self.place(link.a), self.place(link.b)) else {
                continue;
            };
            let points = link_points(a, b, link.script);
            let walked = trail.contains(&(link.a.to_owned(), link.b.to_owned()))
                || trail.contains(&(link.b.to_owned(), link.a.to_owned()));
            draw_link(painter, &link, &points, walked);
            let Some(pointer) = pointer else {
                continue;
            };
            let distance = distance_to_polyline(pointer, &points);
            if distance < 5.0 && hovered.as_ref().is_none_or(|(_, best)| distance < *best) {
                let mut edges = link.a_to_b.clone();
                edges.extend(&link.b_to_a);
                hovered = Some((edges, distance));
            }
        }
        hovered
    }

    pub(super) fn draw_nodes(
        &self,
        painter: &egui::Painter,
        rect: Rect,
        world: &WorldUi,
        current: Option<&str>,
        hovered: Option<&str>,
    ) {
        let query = world.search.trim().to_lowercase();
        for node in &self.graph.nodes {
            if self.hidden.contains(&node.area_index) {
                continue;
            }
            let Some(centre) = self.place(&node.id) else {
                continue;
            };
            if !rect.expand(40.0).contains(centre) {
                continue;
            }
            let found = matches(node, &query);
            let picked = world.selected.as_deref() == Some(node.id.as_str());
            painter.circle_filled(centre, NODE_RADIUS, area_color(node.area_index));
            if node.added {
                painter.circle_stroke(centre, NODE_RADIUS + 2.0, Stroke::new(1.5, Color32::WHITE));
            }
            self.draw_badge(painter, &node.id, centre, world);
            if current == Some(node.id.as_str()) {
                painter.circle_stroke(
                    centre,
                    NODE_RADIUS + 6.0,
                    Stroke::new(3.0, Color32::from_rgb(250, 220, 60)),
                );
            }
            if found || picked {
                painter.circle_stroke(
                    centre,
                    NODE_RADIUS + 4.0,
                    Stroke::new(2.0, Color32::from_rgb(90, 220, 250)),
                );
            }
            let hovered = hovered == Some(node.id.as_str());
            if world.zoom >= LABEL_ZOOM || found || picked || hovered {
                painter.text(
                    centre + Vec2::new(0.0, NODE_RADIUS + 2.0),
                    egui::Align2::CENTER_TOP,
                    node.label(),
                    egui::FontId::proportional(11.0),
                    Color32::from_gray(225),
                );
            }
        }
    }

    /// The worst check of a map as a dot, with its count when close enough.
    fn draw_badge(&self, painter: &egui::Painter, id: &str, centre: Pos2, world: &WorldUi) {
        let Some(severity) = self.graph.worst(id) else {
            return;
        };
        if severity == Severity::Info && !world.show_notes {
            return;
        }
        let badge = centre + Vec2::new(NODE_RADIUS, -NODE_RADIUS);
        painter.circle_filled(badge, 4.5, severity_color(severity));
        let count = self
            .graph
            .checks_of(id)
            .filter(|check| check.severity == severity)
            .count();
        if world.zoom > 0.5 {
            painter.text(
                badge + Vec2::new(5.0, 0.0),
                egui::Align2::LEFT_CENTER,
                count.to_string(),
                egui::FontId::proportional(10.0),
                severity_color(severity),
            );
        }
    }
}
