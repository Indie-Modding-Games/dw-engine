//! The lines between maps: which are shown, their shape, arrows and tooltips.

use super::*;

/// Whether an edge is drawn with the filters set.
pub(super) fn edge_shown(
    world: &WorldUi,
    graph_area: impl Fn(&str) -> Option<i32>,
    edge: &WorldEdge,
) -> bool {
    let kind = if edge.is_exit() {
        world.show_exits
    } else {
        world.show_scripts
    };
    let area_shown =
        |map: &str| graph_area(map).is_some_and(|area| !world.hidden_areas.contains(&area));
    kind && area_shown(&edge.from) && area_shown(&edge.to)
}

/// The lines between two maps: one per pair and kind, with arrows where they lead.
pub(super) struct Link<'a> {
    pub(super) a: &'a str,
    pub(super) b: &'a str,
    pub(super) script: bool,
    pub(super) a_to_b: Vec<&'a WorldEdge>,
    pub(super) b_to_a: Vec<&'a WorldEdge>,
}

pub(super) fn links<'a>(edges: impl Iterator<Item = &'a WorldEdge>) -> Vec<Link<'a>> {
    let mut links: BTreeMap<(&str, &str, bool), Link<'a>> = BTreeMap::new();
    for edge in edges {
        if edge.from == edge.to {
            continue;
        }
        let (a, b) = if edge.from < edge.to {
            (edge.from.as_str(), edge.to.as_str())
        } else {
            (edge.to.as_str(), edge.from.as_str())
        };
        let script = !edge.is_exit();
        let link = links.entry((a, b, script)).or_insert_with(|| Link {
            a,
            b,
            script,
            a_to_b: Vec::new(),
            b_to_a: Vec::new(),
        });
        if edge.from == a {
            link.a_to_b.push(edge);
        } else {
            link.b_to_a.push(edge);
        }
    }
    links.into_values().collect()
}

/// The points of a link's line: straight for exits, bent to one side for script warps.
pub(super) fn link_points(from: Pos2, to: Pos2, script: bool) -> Vec<Pos2> {
    if !script {
        return vec![from, to];
    }
    let middle = from + (to - from) * 0.5;
    let side = (to - from).rot90().normalized() * ((to - from).length() * 0.15).min(40.0);
    let control = middle + side;
    (0..=16)
        .map(|step| {
            let t = step as f32 / 16.0;
            let a = from + (control - from) * t;
            let b = control + (to - control) * t;
            a + (b - a) * t
        })
        .collect()
}

/// A link's line, dashed for script warps, bright where the game walked, with its arrows.
pub(super) fn draw_link(painter: &egui::Painter, link: &Link, points: &[Pos2], walked: bool) {
    let base = if link.script {
        Color32::from_rgb(190, 140, 230)
    } else {
        Color32::from_gray(170)
    };
    let color = if walked {
        Color32::from_rgb(250, 220, 60)
    } else {
        base.gamma_multiply(0.75)
    };
    let width = if walked { 3.0 } else { 1.2 };
    if link.script {
        painter.extend(Shape::dashed_line(
            points,
            Stroke::new(width, color),
            6.0,
            4.0,
        ));
    } else {
        painter.add(Shape::line(points.to_vec(), Stroke::new(width, color)));
    }
    let n = points.len();
    if !link.a_to_b.is_empty() {
        arrow_head(painter, points[n - 1], points[n - 2], color);
    }
    if !link.b_to_a.is_empty() {
        arrow_head(painter, points[0], points[1], color);
    }
}

fn arrow_head(painter: &egui::Painter, tip: Pos2, from: Pos2, color: Color32) {
    let direction = (tip - from).normalized();
    let tip = tip - direction * (NODE_RADIUS + 1.0);
    let back = tip - direction * 8.0;
    let side = direction.rot90() * 4.0;
    painter.add(Shape::convex_polygon(
        vec![tip, back + side, back - side],
        color,
        Stroke::NONE,
    ));
}

pub(super) fn distance_to_polyline(point: Pos2, points: &[Pos2]) -> f32 {
    points
        .windows(2)
        .map(|pair| {
            let (a, b) = (pair[0], pair[1]);
            let ab = b - a;
            let t = ((point - a).dot(ab) / ab.length_sq().max(1e-6)).clamp(0.0, 1.0);
            (a + ab * t).distance(point)
        })
        .fold(f32::INFINITY, f32::min)
}

pub(super) fn edge_tooltip(edges: &[&WorldEdge]) -> String {
    edges
        .iter()
        .map(|edge| match &edge.kind {
            EdgeKind::Script { guards, .. } if !guards.is_empty() => {
                format!("{}\n    {} {guards}", edge.label(), text::world_if())
            }
            _ => edge.label(),
        })
        .collect::<Vec<_>>()
        .join("\n")
}
