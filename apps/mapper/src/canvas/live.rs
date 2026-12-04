//! The game's characters on the map while a game shows it.

use super::*;

/// The game's characters where they are now, and the part of the background its window shows.
pub(super) fn draw_live(
    painter: &egui::Painter,
    live: &crate::live::LivePanel,
    mapper: &Mapper,
    to_screen: &impl Fn(Vec2) -> Pos2,
) {
    let (Some(view), Some(map)) = (live.shows(mapper), &mapper.map) else {
        return;
    };
    if let Some(rect) = view.view {
        let corners = egui::Rect::from_min_max(
            to_screen(Vec2::new(rect.x, rect.y)),
            to_screen(Vec2::new(rect.x + rect.w, rect.y + rect.h)),
        );
        painter.rect_stroke(
            corners,
            0.0,
            Stroke::new(1.5, colors::LIVE_VIEW),
            egui::StrokeKind::Middle,
        );
    }
    let mut labels = LabelStack::default();
    let mut actor = |actor: &mapper_live::Actor, color: Color32, name: &str| {
        let from = glam::Vec3::new(actor.x, actor.y, actor.z);
        let [dx, dz] = actor.facing();
        let to = from + glam::Vec3::new(dx, 0.0, dz) * LIVE_ARROW;
        let project = |world| map.camera.project_to_background(world).map(|at| at.pixel);
        let (Some(from), Some(to)) = (project(from), project(to)) else {
            return;
        };
        let (from, to) = (to_screen(from), to_screen(to));
        painter.arrow(from, to - from, Stroke::new(2.5, color));
        painter.circle_filled(from, 6.0, color);
        painter.circle_stroke(from, 6.0, Stroke::new(1.5, Color32::BLACK));
        labels.place(painter, from, name, color);
    };
    for npc in &view.npcs {
        let name = format!("{} {}", text::live_npc(), npc.id.unwrap_or(-1));
        actor(npc, colors::LIVE_NPC, &name);
    }
    if let Some(partner) = &view.partner {
        actor(partner, colors::LIVE_PARTNER, text::live_partner());
    }
    if let Some(player) = &view.player {
        actor(player, colors::LIVE_PLAYER, text::live_player());
    }
}

/// Labels that move up out of each other's way (the game's characters often stand together).
#[derive(Default)]
struct LabelStack {
    placed: Vec<egui::Rect>,
}

impl LabelStack {
    /// The most a label moves up before it is drawn where it overlaps.
    const MOST_STEPS: usize = 6;

    fn place(&mut self, painter: &egui::Painter, at: Pos2, text: &str, color: Color32) {
        let mut rect = label_rect(painter, at, text, color);
        for _ in 0..Self::MOST_STEPS {
            if !self.placed.iter().any(|known| known.intersects(rect)) {
                break;
            }
            rect = rect.translate(egui::vec2(0.0, -(rect.height() + 1.0)));
        }
        label_in(painter, rect, text, color);
        self.placed.push(rect);
    }
}
