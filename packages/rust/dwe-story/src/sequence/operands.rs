//! The operands of the story's commands: numbers, ground points, frames and turns.

use super::*;

/// Turns from `from` to `to` the short way.
pub(super) fn lerp_angle(from: f32, to: f32, done: f32) -> f32 {
    let delta = (to - from + PI).rem_euclid(TAU) - PI;
    from + delta * done
}

/// A number operand: a literal, `story.PLAYER`/`PLAYER`, `story.PARTNER`/`PARTNER`.
pub fn number(expr: &Expr) -> Option<i64> {
    match expr.unparen() {
        Expr::Number(value) => Some(*value),
        Expr::Name(name) => named(name),
        Expr::Field(object, name) if matches!(object.as_ref(), Expr::Name(n) if n == "story") => {
            named(name)
        }
        _ => None,
    }
}

pub(super) fn named(name: &str) -> Option<i64> {
    match name {
        "PLAYER" => Some(PLAYER),
        "PARTNER" => Some(PARTNER),
        _ => None,
    }
}

/// A point of the original's ground (x, z) in world space.
pub fn ground_point(x: i64, z: i64) -> Vec3 {
    let world = from_original_axes(Vec3::new(x as f32, 0.0, z as f32));
    Vec3::new(world.x, 0.0, world.z)
}

/// The original's (x, z) of a world point.
pub fn original_point(world: Vec3) -> (i64, i64) {
    let original = from_original_axes(world);
    (original.x.round() as i64, original.z.round() as i64)
}

/// The operands a command moves to, as (x, z) positions in its operand list.
pub fn point_operands(command: &str) -> Option<(usize, usize)> {
    match command {
        "entity_walk_to"
        | "entity_walk_to_with_camera"
        | "entity_move_to"
        | "entity_move_to_with_camera"
        | "move_camera_to" => Some((1, 2)),
        _ => None,
    }
}

/// The operand that holds a command's length in frames, if it has one.
pub fn frames_operand(command: &str) -> Option<usize> {
    match command {
        "delay" | "move_camera_to" => Some(0),
        "move_camera_to_entity" => Some(1),
        "entity_move_to_entity" | "entity_move_to_entity_with_camera" => Some(2),
        "entity_move_to"
        | "entity_move_to_with_camera"
        | "entity_move_to_axis"
        | "entity_move_to_axis_with_camera" => Some(3),
        _ => None,
    }
}

/// Whether a command only changes the story's state at once (no time, no wait, no move), so
/// "play from here" runs it before the statement chosen.
pub fn sets_state(command: &str) -> bool {
    !matches!(
        command,
        "show_textbox"
            | "set_selection"
            | "fadeout_hud"
            | "delay"
            | "wait_for_entity"
            | "start_battle"
            | "call_routine"
            | "call_partner_routine"
            | "play_sound"
            | "play_animation"
            | "warp_to"
            | "teleport"
            | "jump_to_file"
            | "move_object_to"
            | "rotate_3d_object"
            | "move_boulder"
            | "spawn_sprite_at_entity"
            | "spawn_sprite_at_location"
    ) && !command.starts_with("entity_")
        && !command.starts_with("move_camera")
}
/// A count of frames from an operand: at least one.
pub(super) fn frames_of(operand: i64) -> u32 {
    operand.clamp(1, i64::from(u32::MAX)) as u32
}
/// The yaw of the original's rotation operand.
pub(super) fn yaw_of(rotation: i64) -> f32 {
    yaw_from_original((rotation & 0xFFF) as i32)
}

/// The original's rotation operand of a yaw.
pub fn rotation_of(yaw: f32) -> i64 {
    i64::from(rotation_facing(forward_of_yaw(yaw)))
}
