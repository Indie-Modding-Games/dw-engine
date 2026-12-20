//! Connecting the new map: clearing a copy's exits, joining an exit both ways and placing
//! the door its trigger cell needs.

use super::*;

/// Makes every exit lead nowhere and frees the cells of their triggers (a trigger without a target
/// is a dead warp for a pack's map), except the cells of `kept`, which the caller connects.
pub(super) fn clear_exits(document: &mut MapDocument, bands: &TriggerBands, kept: Option<i32>) {
    for warp in &mut document.warps {
        warp.target_map = -1;
        warp.target_map_id = None;
        warp.target_exit = -1;
    }
    let cells: Vec<Cell> = document
        .collision
        .cells()
        .filter(|&(_, value)| match bands.band(value) {
            TriggerBand::Exit(exit) => Some(i32::from(exit)) != kept,
            _ => false,
        })
        .map(|(cell, _)| cell)
        .collect();
    for cell in cells {
        document.collision.set(cell, FREE);
    }
}

/// Makes the new map's exit lead to the connection's map and exit, with trigger cells to walk
/// into: two free cells next to each other nearest the bottom of the background when it has none,
/// and the arrival on the free cell nearest the middle of what the camera shows.
pub(super) fn connect_exit(
    vfs: &Vfs,
    table: &MapTable,
    bands: &TriggerBands,
    document: &mut MapDocument,
    connection: &Connection,
) -> Result<()> {
    let invalid = |message: String| Err(Error::Invalid(message));
    let Some(entry) = table.find(&connection.map) else {
        return invalid(format!("there is no map '{}'", connection.map));
    };
    let other = load_map(vfs, &connection.map)?;
    if !other.warps.iter().any(|warp| warp.exit == connection.exit) {
        return invalid(format!(
            "the map '{}' has no exit {}",
            connection.map, connection.exit
        ));
    }
    let Some(warp) = document
        .warps
        .iter_mut()
        .find(|warp| warp.exit == connection.own_exit)
    else {
        return invalid(format!("the new map has no exit {}", connection.own_exit));
    };
    warp.target_map = if entry.original_index {
        entry.index
    } else {
        -1
    };
    warp.target_map_id = Some(connection.map.clone());
    warp.target_exit = connection.exit;
    place_door(document, bands, connection.own_exit)?;
    Ok(())
}

/// Gives an exit that has no trigger cells a door: two cells of free ground the camera shows,
/// low and central on the background, and an arrival a few cells inside from them. Answers whether
/// the map changed; an exit that already has cells is left alone.
pub fn place_door(document: &mut MapDocument, bands: &TriggerBands, exit: i32) -> Result<bool> {
    let invalid = |message: String| Err(Error::Invalid(message));
    let Some(trigger) = u8::try_from(exit)
        .ok()
        .and_then(|exit| bands.exit_trigger(exit))
    else {
        return invalid(format!("there is no exit {exit}"));
    };
    if !document.warps.iter().any(|warp| warp.exit == exit) {
        return invalid(format!("the map '{}' has no exit {exit}", document.id));
    }
    if document
        .collision
        .cells()
        .any(|(_, value)| value == trigger)
    {
        return Ok(false);
    }
    let camera = MapCamera::new(document.camera_desc());
    let size = document.camera_desc().background_size;
    let shown: Vec<(Cell, glam::Vec2)> = document
        .collision
        .cells()
        .filter(|&(_, value)| value == FREE)
        .filter_map(|(cell, _)| {
            let point = camera.project_to_background(world::cell_center(cell))?;
            (point.pixel.cmpge(glam::Vec2::ZERO).all() && point.pixel.cmplt(size).all())
                .then_some((cell, point.pixel))
        })
        .collect();
    let is_free = |cell: Cell| shown.iter().any(|&(other, _)| other == cell);
    let middle = size.x / 2.0;
    let door = shown
        .iter()
        .filter(|&&(cell, _)| is_free(Cell::new(cell.column + 1, cell.row)))
        .max_by(|(_, a), (_, b)| {
            (a.y - (a.x - middle).abs()).total_cmp(&(b.y - (b.x - middle).abs()))
        })
        .map(|&(cell, _)| cell);
    let Some(door) = door else {
        return invalid("the camera shows no free ground for an exit".to_owned());
    };
    let beside = Cell::new(door.column + 1, door.row);
    document.collision.set(door, trigger);
    document.collision.set(beside, trigger);
    // The arrival: free ground ARRIVAL_STEPS cells from the door (or the nearest there is),
    // the one nearest the middle of what the camera shows.
    let centre = shown.iter().map(|&(_, pixel)| pixel).sum::<glam::Vec2>() / shown.len() as f32;
    let steps = |cell: Cell| {
        (cell.column - door.column)
            .abs()
            .max((cell.row - door.row).abs())
    };
    let arrival = shown
        .iter()
        .filter(|&&(cell, _)| cell != door && cell != beside)
        .min_by(|&&(a, pa), &&(b, pb)| {
            (steps(a) - ARRIVAL_STEPS)
                .abs()
                .cmp(&(steps(b) - ARRIVAL_STEPS).abs())
                .then(pa.distance(centre).total_cmp(&pb.distance(centre)))
        })
        .map(|&(cell, _)| cell)
        .unwrap_or(door);
    let point = world::from_original_axes(world::cell_center(arrival));
    if let Some(warp) = document.warps.iter_mut().find(|warp| warp.exit == exit) {
        warp.spawn = RawVec3 {
            x: point.x.round() as i32,
            y: 0,
            z: point.z.round() as i32,
        };
    }
    Ok(true)
}

/// How many cells from its door a placed exit's arrival is.
pub(super) const ARRIVAL_STEPS: i32 = 3;
