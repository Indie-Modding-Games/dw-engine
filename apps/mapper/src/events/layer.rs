//! The Eventos layer on the canvas.

use super::*;

/// Draws the layer; returns the map change labels, for clicks and tooltips.
pub fn draw(
    painter: &egui::Painter,
    mapper: &Mapper,
    to_screen: &impl Fn(Vec2) -> Pos2,
) -> Vec<JumpHit> {
    let Some(map) = &mapper.map else {
        return Vec::new();
    };
    let mut layer = EventLayer {
        painter,
        mapper,
        map,
        names: names(mapper),
        to_screen,
        hits: Vec::new(),
        stacked: 0,
        piles: Vec::new(),
    };
    let labels = mapper.view.zoom >= LABEL_ZOOM;
    for event in &map.events.events {
        let color = event_color(event);
        if !event.cells.is_empty() {
            draw_group(painter, map, &event.cells, color, to_screen);
        }
        if labels {
            layer.draw_event(event, color);
        }
    }
    layer.finish()
}

/// The layer while it draws: what it draws with, the labels listed on the left so far and the
/// map change labels it will click on.
struct EventLayer<'a, F> {
    painter: &'a egui::Painter,
    mapper: &'a Mapper,
    map: &'a OpenMap,
    names: Option<Names<'a>>,
    to_screen: &'a F,
    hits: Vec<JumpHit>,
    stacked: usize,
    piles: Vec<Pile>,
}

impl<F: Fn(Vec2) -> Pos2> EventLayer<'_, F> {
    /// An event's label where it runs (or listed on the left when it runs nowhere on the map)
    /// and its map changes.
    fn draw_event(&mut self, event: &Event, color: Color32) {
        let painter = self.painter;
        let anchor = self.anchor(event);
        let on_map = anchor.is_some();
        let anchor = anchor.unwrap_or_else(|| self.next_listed(8.0));
        if on_map {
            if !matches!(event.kind, EventKind::Talk { .. }) {
                crate::canvas::label_at(painter, anchor, &section_tag(event), color);
            }
        } else {
            let tag = format!("{} {}", text::event_kind(event.kind), section_tag(event));
            crate::canvas::label_left(painter, anchor, &tag, color);
        }
        for jump in &event.jumps {
            let Some(target) = &jump.to_map else { continue };
            let Ok(exit) = i32::try_from(jump.exit) else {
                continue;
            };
            let tooltip = jump_tooltip(self.names.as_ref(), jump);
            let entry = (text::jump_label(jump), target.clone(), exit, tooltip);
            if on_map {
                self.jump_arrow(anchor, target, entry);
            } else {
                self.listed_jump(entry);
            }
        }
    }

    fn anchor(&self, event: &Event) -> Option<Pos2> {
        let (map, to_screen) = (self.map, self.to_screen);
        match event.kind {
            EventKind::Step | EventKind::Confirm => event
                .centre_cell()
                .and_then(|cell| project(map, world::cell_center(cell)))
                .map(to_screen),
            EventKind::Talk { slot } => talk_badge(self.painter, map, slot, event, to_screen),
            EventKind::MapEntry | EventKind::MapLoaded => None,
        }
    }

    /// The next place in the list on the left, `x` points in.
    fn next_listed(&mut self, x: f32) -> Pos2 {
        self.stacked += 1;
        (self.to_screen)(Vec2::ZERO) + egui::vec2(x, self.stacked as f32 * STACK_GAP)
    }

    /// A map change of an event on the map: an arrow its way, its label piled with the others
    /// whose arrows end there. The labels stay inside the canvas.
    fn jump_arrow(&mut self, anchor: Pos2, target: &str, entry: PileEntry) {
        let area = self.painter.clip_rect().shrink(JUMP_MARGIN);
        let toward = jump_direction(self.map, self.mapper, anchor, target, self.to_screen);
        let tip = area.clamp(anchor + toward * JUMP_ARROW);
        self.painter
            .arrow(anchor, tip - anchor, Stroke::new(1.5, colors::JUMP));
        match self
            .piles
            .iter_mut()
            .find(|pile| pile.tip.distance(tip) <= PILE_RADIUS)
        {
            Some(pile) => pile.jumps.push(entry),
            None => self.piles.push(Pile {
                tip,
                jumps: vec![entry],
            }),
        }
    }

    /// A map change of an event listed on the left, under it.
    fn listed_jump(&mut self, (label, map, exit, tooltip): PileEntry) {
        let at = self.next_listed(24.0);
        let rect = crate::canvas::label_left(self.painter, at, &label, colors::JUMP);
        self.hits.push(JumpHit {
            rect,
            map,
            exit,
            tooltip,
        });
    }

    /// The map changes whose arrows end at one point show as one label with their count.
    fn finish(mut self) -> Vec<JumpHit> {
        for pile in std::mem::take(&mut self.piles) {
            let labels: Vec<&str> = pile
                .jumps
                .iter()
                .map(|(label, ..)| label.as_str())
                .collect();
            let rect = crate::canvas::label_at(
                self.painter,
                pile.tip,
                &text::jump_pile(&labels),
                colors::JUMP,
            );
            let (_, map, exit, _) = &pile.jumps[0];
            self.hits.push(JumpHit {
                rect,
                map: map.clone(),
                exit: *exit,
                tooltip: pile.tooltip(),
            });
        }
        self.hits
    }
}

/// A map change label: its text, map, exit and tooltip.
type PileEntry = (String, String, i32, String);

/// Map change labels whose arrows end at one point: each one's label, map, exit and tooltip.
struct Pile {
    tip: Pos2,
    jumps: Vec<PileEntry>,
}

impl Pile {
    fn tooltip(&self) -> String {
        if self.jumps.len() == 1 {
            return self.jumps[0].3.clone();
        }
        self.jumps
            .iter()
            .take(MOST_PILE_LINES)
            .map(|(label, _, _, tooltip)| format!("{label}\n{tooltip}"))
            .chain((self.jumps.len() > MOST_PILE_LINES).then(|| "…".to_owned()))
            .collect::<Vec<_>>()
            .join("\n\n")
    }
}
