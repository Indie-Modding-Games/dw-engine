//! Over the map: each character's walks with arrows and step numbers, the turns, the camera's
//! points, the markers a drag moves, everyone where the playhead has them, and how far the game's
//! characters are from there.

use super::*;

pub fn draw(painter: &egui::Painter, app: &MapperApp, to_screen: &impl Fn(Vec2) -> Pos2) {
    let mapper = &app.mapper;
    if !mapper.timeline.shown || mapper.section.is_none() {
        return;
    }
    let (Some(map), Some(sequence)) = (&mapper.map, mapper.sequence()) else {
        return;
    };
    let project = |world: Vec3| {
        map.camera
            .project_to_background(world)
            .map(|at| to_screen(at.pixel))
    };
    let selected = mapper
        .section
        .as_ref()
        .and_then(|open| open.selected.as_ref());
    for track in sequence.tracks() {
        if matches!(track, Track::Actor(_) | Track::Camera) {
            draw_ways(painter, &sequence, track, selected, &project);
        }
    }
    for handle in mapper.handles(&sequence) {
        let at = to_screen(handle.at);
        let dragging = mapper.timeline.dragging.as_ref() == Some(&handle.path);
        let chosen = selected == Some(&handle.path);
        painter.add(crate::canvas::diamond(at, 6.0, track_color(handle.track)));
        if chosen || dragging {
            painter.circle_stroke(at, 9.0, Stroke::new(2.0, colors::SELECTED));
        }
    }
    for track in sequence.tracks() {
        draw_pose(
            painter,
            &sequence,
            track,
            mapper.timeline.playhead,
            &project,
        );
    }
    for (_, _, game, model) in drift(mapper, app.live.shows(mapper), &sequence) {
        if let (Some(a), Some(b)) = (project(game), project(model)) {
            painter.add(Shape::dashed_line(
                &[a, b],
                Stroke::new(1.5, Color32::LIGHT_RED),
                5.0,
                3.0,
            ));
        }
    }
}

/// A track's walks as numbered arrows and its turns as dashed ones.
fn draw_ways(
    painter: &egui::Painter,
    sequence: &Sequence,
    track: Track,
    selected: Option<&StmtPath>,
    project: &impl Fn(Vec3) -> Option<Pos2>,
) {
    let color = track_color(track);
    let mut step = 0;
    for cue in sequence.cues.iter().filter(|cue| cue.track == track) {
        let width = if selected == Some(&cue.path) {
            3.0
        } else {
            1.8
        };
        let stroke = Stroke::new(width, color);
        if let Some((from, to)) = cue.way
            && let (Some(a), Some(b)) = (project(from), project(to))
        {
            step += 1;
            draw_walk(painter, track, step, a, b, stroke);
        } else if let Some(yaw) = cue.facing
            && let Some(pose) = sequence.pose_at(track, cue.start as f32)
            && let (Some(a), Some(b)) = (
                project(pose.position),
                project(pose.position + Vec3::new(yaw.sin(), 0.0, yaw.cos()) * FACING),
            )
        {
            painter.add(Shape::dashed_line(&[a, b], stroke, 4.0, 3.0));
            painter.arrow(a + (b - a) * 0.7, (b - a) * 0.3, stroke);
        }
    }
}

fn draw_walk(painter: &egui::Painter, track: Track, step: u32, a: Pos2, b: Pos2, stroke: Stroke) {
    let color = stroke.color;
    painter.arrow(a, b - a, stroke);
    if track == Track::Camera {
        frustum(painter, b, color, false);
    }
    let middle = a + (b - a) * 0.5;
    let number = format!("{step}");
    let rect = crate::canvas::label_rect(painter, middle + egui::vec2(0.0, 14.0), &number, color);
    crate::canvas::label_in(painter, rect, &number, color);
}

/// Where the playhead has a track: the camera's frustum, or a character facing its way.
fn draw_pose(
    painter: &egui::Painter,
    sequence: &Sequence,
    track: Track,
    frame: f32,
    project: &impl Fn(Vec3) -> Option<Pos2>,
) {
    let Some(pose) = sequence.pose_at(track, frame) else {
        return;
    };
    let Some(at) = project(pose.position) else {
        return;
    };
    let color = track_color(track);
    match track {
        Track::Camera => frustum(painter, at, color, true),
        Track::Actor(_) => {
            let ahead = pose.position + Vec3::new(pose.yaw.sin(), 0.0, pose.yaw.cos()) * FACING;
            if let Some(tip) = project(ahead) {
                painter.arrow(at, tip - at, Stroke::new(2.5, Color32::WHITE));
            }
            painter.circle_filled(at, 7.0, color);
            painter.circle_stroke(at, 7.0, Stroke::new(1.5, Color32::BLACK));
            crate::canvas::label_at(painter, at, &text::track_name(track), color);
        }
        _ => {}
    }
}

/// A camera marker: a frustum opening down from its point, filled for where it is now.
fn frustum(painter: &egui::Painter, at: Pos2, color: Color32, now: bool) {
    let points = vec![
        at + egui::vec2(-4.0, -10.0),
        at + egui::vec2(4.0, -10.0),
        at + egui::vec2(11.0, 6.0),
        at + egui::vec2(-11.0, 6.0),
    ];
    let fill = if now {
        color.gamma_multiply(0.6)
    } else {
        Color32::TRANSPARENT
    };
    painter.add(Shape::convex_polygon(points, fill, Stroke::new(1.5, color)));
    painter.circle_filled(at, 2.5, color);
}
