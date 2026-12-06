//! The ruler, the rows with their blocks and the playhead; a drag on a block's right edge changes
//! its frames, a click picks a block, anything else puts the playhead.

use super::*;

/// The lanes' geometry this frame.
struct Lanes<'a> {
    sequence: &'a Sequence,
    tracks: Vec<Track>,
    rect: Rect,
    zoom: f32,
}

pub(super) fn lanes(
    app: &mut MapperApp,
    ui: &mut egui::Ui,
    sequence: &Sequence,
    actions: &mut Vec<Action>,
) {
    let tracks = sequence.tracks();
    let zoom = app.timeline_ui.zoom;
    let frames = sequence.length.max(1) + FRAMES_PER_SECOND * 2;
    let size = egui::vec2(
        (frames as f32 * zoom).max(ui.available_width()),
        RULER + ROW * tracks.len() as f32,
    );
    let (response, painter) = ui.allocate_painter(size, Sense::click_and_drag());
    let lanes = Lanes {
        sequence,
        tracks,
        rect: response.rect,
        zoom,
    };
    lanes.draw_ruler(&painter, frames);
    lanes.draw_stripes(&painter);
    let state = &mut app.timeline_ui;
    let selected = app
        .mapper
        .section
        .as_ref()
        .and_then(|open| open.selected.clone());
    lanes.gesture(ui, &response, state, actions);
    for cue in &sequence.cues {
        lanes.draw_block(&painter, cue, state, selected.as_ref());
    }
    lanes.draw_marks(&painter, app.mapper.timeline.playhead);
    lanes.hover(ui, &response, state);
}

impl Lanes<'_> {
    fn x_of(&self, frame: f32) -> f32 {
        self.rect.left() + frame * self.zoom
    }

    fn frame_of(&self, x: f32) -> f32 {
        ((x - self.rect.left()) / self.zoom).max(0.0)
    }

    fn block(&self, cue: &Cue, frames: u32) -> Rect {
        let row = self
            .tracks
            .iter()
            .position(|track| *track == cue.track)
            .unwrap_or(0);
        let top = self.rect.top() + RULER + ROW * row as f32 + 3.0;
        let left = self.x_of(cue.start as f32);
        let width = (frames as f32 * self.zoom).max(4.0);
        Rect::from_min_size(Pos2::new(left, top), egui::vec2(width, ROW - 6.0))
    }

    fn under(&self, at: Pos2) -> Option<&Cue> {
        self.sequence
            .cues
            .iter()
            .rev()
            .find(|cue| self.block(cue, cue.frames).expand(1.0).contains(at))
    }

    /// The block whose frames a drag from this point changes: an editable one with its right
    /// edge there.
    fn edge_at(&self, at: Pos2) -> Option<&Cue> {
        self.sequence.cues.iter().rev().find(|cue| {
            let rect = self.block(cue, cue.frames);
            cue.routine.is_none()
                && frames_operand(&cue.command).is_some()
                && (at.x - rect.right()).abs() <= EDGE_GRAB
                && rect.y_range().contains(at.y)
        })
    }

    /// A tick a second, a number every second.
    fn draw_ruler(&self, painter: &egui::Painter, frames: u32) {
        let rect = self.rect;
        painter.rect_filled(
            Rect::from_min_size(rect.min, egui::vec2(rect.width(), RULER)),
            0.0,
            Color32::from_gray(35),
        );
        let mut second = 0;
        while second * FRAMES_PER_SECOND <= frames {
            let x = self.x_of((second * FRAMES_PER_SECOND) as f32);
            painter.line_segment(
                [
                    Pos2::new(x, rect.top() + RULER - 6.0),
                    Pos2::new(x, rect.bottom()),
                ],
                Stroke::new(1.0, Color32::from_gray(45)),
            );
            painter.text(
                Pos2::new(x + 2.0, rect.top() + 2.0),
                Align2::LEFT_TOP,
                format!("{second} s"),
                FontId::monospace(10.0),
                Color32::GRAY,
            );
            second += 1;
        }
    }

    fn draw_stripes(&self, painter: &egui::Painter) {
        let rect = self.rect;
        for row in (1..self.tracks.len()).step_by(2) {
            let top = rect.top() + RULER + ROW * row as f32;
            painter.rect_filled(
                Rect::from_min_size(Pos2::new(rect.left(), top), egui::vec2(rect.width(), ROW)),
                0.0,
                Color32::from_white_alpha(8),
            );
        }
    }

    fn gesture(
        &self,
        ui: &egui::Ui,
        response: &egui::Response,
        state: &mut TimelineUi,
        actions: &mut Vec<Action>,
    ) {
        let pointer = response.interact_pointer_pos().or(response.hover_pos());
        // A drag starts some points away from where the button went down: the edge is where it went.
        if response.drag_started()
            && let Some(at) = ui.input(|input| input.pointer.press_origin())
        {
            state.edge = self.edge_at(at).map(|cue| (cue.path.clone(), cue.frames));
        }
        if state.edge.is_some() {
            self.drag_edge(response, pointer, state, actions);
        } else if response.clicked()
            && let Some(at) = pointer
        {
            match self.under(at) {
                Some(cue) => actions.push(Action::SelectCue(cue.path.clone())),
                None => actions.push(Action::SetPlayhead(self.frame_of(at.x))),
            }
        } else if response.dragged()
            && let Some(at) = pointer
        {
            actions.push(Action::SetPlayhead(self.frame_of(at.x)));
        }
    }

    fn drag_edge(
        &self,
        response: &egui::Response,
        pointer: Option<Pos2>,
        state: &mut TimelineUi,
        actions: &mut Vec<Action>,
    ) {
        let Some((path, frames)) = &mut state.edge else {
            return;
        };
        if let (Some(at), Some(cue)) = (pointer, self.sequence.cue_of(path)) {
            *frames = ((at.x - self.x_of(cue.start as f32)) / self.zoom)
                .round()
                .max(1.0) as u32;
        }
        if !response.drag_stopped() {
            return;
        }
        let (path, frames) = state.edge.take().unwrap_or_default();
        if self
            .sequence
            .cue_of(&path)
            .is_some_and(|cue| cue.frames != frames)
        {
            actions.push(Action::SetCueFrames { path, frames });
        }
    }

    fn draw_block(
        &self,
        painter: &egui::Painter,
        cue: &Cue,
        state: &TimelineUi,
        selected: Option<&StmtPath>,
    ) {
        let frames = match &state.edge {
            Some((path, frames)) if *path == cue.path => *frames,
            _ => cue.frames,
        };
        let area = self.block(cue, frames);
        let color = track_color(cue.track);
        let fill = if cue.estimated {
            color.gamma_multiply(0.35)
        } else {
            color.gamma_multiply(0.7)
        };
        painter.rect_filled(area, 3.0, fill);
        if cue.estimated {
            hatch(painter, area, color);
        }
        if cue.cut {
            painter.line_segment(
                [area.right_top(), area.right_bottom()],
                Stroke::new(2.0, Color32::LIGHT_RED),
            );
        }
        if cue.hold == Hold::Player {
            // Waits for the player: a bar and the words, where they fit.
            painter.line_segment(
                [area.right_top(), area.right_bottom()],
                Stroke::new(3.0, Color32::WHITE),
            );
        }
        block_label(painter, cue, area);
        if selected == Some(&cue.path) {
            painter.rect_stroke(
                area,
                3.0,
                Stroke::new(2.0, Color32::WHITE),
                StrokeKind::Outside,
            );
        }
        if state.game_at.as_ref() == Some(&cue.path) {
            painter.rect_stroke(
                area.expand(2.0),
                3.0,
                Stroke::new(2.0, Color32::from_rgb(255, 150, 40)),
                StrokeKind::Outside,
            );
        }
    }

    /// The section's end, when it ends, and the playhead.
    fn draw_marks(&self, painter: &egui::Painter, playhead: f32) {
        let rect = self.rect;
        if self.sequence.ends {
            let x = self.x_of(self.sequence.length as f32);
            painter.line_segment(
                [
                    Pos2::new(x, rect.top() + RULER),
                    Pos2::new(x, rect.bottom()),
                ],
                Stroke::new(2.0, Color32::LIGHT_RED),
            );
        }
        let x = self.x_of(playhead);
        painter.line_segment(
            [Pos2::new(x, rect.top()), Pos2::new(x, rect.bottom())],
            Stroke::new(2.0, Color32::from_rgb(255, 80, 80)),
        );
        painter.add(Shape::convex_polygon(
            vec![
                Pos2::new(x - 5.0, rect.top()),
                Pos2::new(x + 5.0, rect.top()),
                Pos2::new(x, rect.top() + 7.0),
            ],
            Color32::from_rgb(255, 80, 80),
            Stroke::NONE,
        ));
    }

    /// A block's tooltip, or the resize cursor over an edge a drag changes.
    fn hover(&self, ui: &egui::Ui, response: &egui::Response, state: &TimelineUi) {
        if state.edge.is_none()
            && let Some(cue) = response.hover_pos().and_then(|at| self.under(at))
        {
            response.clone().on_hover_text_at_pointer(cue_hint(cue));
        } else if let Some(at) = response.hover_pos()
            && self.edge_at(at).is_some()
        {
            ui.ctx().set_cursor_icon(egui::CursorIcon::ResizeHorizontal);
        }
    }
}

/// A guess: hatched.
fn hatch(painter: &egui::Painter, area: Rect, color: Color32) {
    let mut x = area.left() + 4.0;
    while x < area.right() {
        painter.line_segment(
            [
                Pos2::new(x, area.bottom()),
                Pos2::new((x + 6.0).min(area.right()), area.top()),
            ],
            Stroke::new(1.0, color.gamma_multiply(0.6)),
        );
        x += 8.0;
    }
}

fn block_label(painter: &egui::Painter, cue: &Cue, area: Rect) {
    let label = match cue.hold {
        Hold::Player => format!("{} · {}", short(&cue.command), text::hold_player()),
        _ => short(&cue.command).to_owned(),
    };
    let galley = painter.layout_no_wrap(label, FontId::proportional(11.0), Color32::WHITE);
    if galley.size().x + 6.0 <= area.width() {
        painter.galley(
            Pos2::new(area.left() + 3.0, area.center().y - galley.size().y * 0.5),
            galley,
            Color32::WHITE,
        );
    }
}

/// What a block's tooltip says.
fn cue_hint(cue: &Cue) -> String {
    let hold = match cue.hold {
        Hold::Runs => text::hold_runs(),
        Hold::Frames => text::hold_frames(),
        Hold::Player => text::hold_player(),
        Hold::Movement => text::hold_movement(),
        Hold::Ends => text::hold_ends(),
    };
    let mut lines = vec![
        cue.command.clone(),
        format!("{} → {}", cue.start, text::frames(cue.frames)),
        hold.to_owned(),
    ];
    if cue.estimated {
        lines.push(text::cue_estimated().to_owned());
    }
    if cue.cut {
        lines.push(text::cue_cut().to_owned());
    }
    if let Some(routine) = &cue.routine {
        lines.push(format!("{} {routine}", text::cue_from_routine()));
    }
    if cue.routine.is_none() && frames_operand(&cue.command).is_some() {
        lines.push(text::cue_edge_hint().to_owned());
    }
    lines.join("\n")
}

/// A command's name without its family's prefix, for a block.
pub(super) fn short(command: &str) -> &str {
    command
        .strip_prefix("entity_")
        .or_else(|| command.strip_prefix("story_"))
        .unwrap_or(command)
}
