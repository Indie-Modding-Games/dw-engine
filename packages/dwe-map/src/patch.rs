//! Partial overrides of a map's data (apps/docs/formats/maps.md, "Parches";
//! packages/content/schemas/map_patch.schema.json), applied exactly as the engine applies them
//! (packages/engine/assets/src/AssetsMapPatch.cpp). A pack ships `map/<id>/patch` next to the map's
//! `map/<id>/data` to change one exit, one NPC slot, an object's sprite or instance, a light or the
//! camera field by field, add NPCs, and the collision whole or by rectangles of cells. The patches of the
//! pack whose data wins and of every pack above it apply in stack order; a field a patch gives
//! replaces the data's whole (a vector, a list of waypoints).

use std::path::Path;

use dwe_pack::{AssetId, MountedPack, Vfs};
use serde_yaml_ng::{Mapping, Value};

use crate::collision::{Collision, CollisionSection};
use crate::document::{ExitPatch, MapDocument};
use crate::load::{map_data_id, map_folder};
use crate::reader::{
    Checked, expect_keys, field, integer, optional_integer, sequence, whole_number,
};
use crate::world::{Cell, GRID_SIZE};
use crate::{Error, Result};

/// The last segment of a map's patch id.
pub const PATCH_LEAF: &str = "patch";

// The sections of a patch, named as the parts of the data they change.
const CAMERA: &str = "camera";
const LIGHTS: &str = "lights";
const WARPS: &str = "warps";
const NPCS: &str = "npcs";
// Whole NPC records a patch puts after the data's (the data's `npcs` keys).
const NPCS_ADD: &str = "npcs_add";
// The NPCs a map holds (map.schema.json: npcs, maxItems).
const MOST_NPCS: usize = 8;
const OBJECTS: &str = "objects";
const SPRITES: &str = "sprites";
const INSTANCES: &str = "instances";
const COLLISION: &str = "collision";
// A whole collision grid, and rectangles of cells.
const GRID: &str = "grid";
const CELLS: &str = "cells";
// What names the entry a change is for: its place in the data's list, or an exit's number.
const INDEX: &str = "index";
const EXIT: &str = "exit";

/// The context of a patch's own problems.
const PATCH_CONTEXT: &str = "map patch";

/// A map's patch as [`patch_map_document`] applies it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct MapPatchText {
    pub pack: String,
    /// Whether the pack has the base's rights: the exits it changes are checked as the base's.
    pub base_rights: bool,
    /// The file, for the errors.
    pub file: String,
    pub text: String,
}

/// The asset id of a map's patch, `map/<id>/patch`; a namespaced id is a folder per part,
/// `map/<pack>/<name>/patch`, as the data's.
pub fn map_patch_id(map_id: &str) -> Result<AssetId> {
    Ok(AssetId::parse(&format!(
        "{}{PATCH_LEAF}",
        map_folder(map_id)
    ))?)
}

/// A change to one entry of one of the data's lists: the entry's number and the patch's mapping,
/// whose other keys replace the entry's.
struct EntryChange {
    number: i32,
    fields: Mapping,
}

/// A rectangle of collision cells set to one value.
#[derive(Clone, Copy)]
struct CellChange {
    column: i32,
    row: i32,
    width: i32,
    height: i32,
    value: u8,
}

/// A patch as read.
#[derive(Default)]
struct MapPatch {
    camera: Option<Mapping>,
    lights: Vec<EntryChange>,
    warps: Vec<EntryChange>,
    npcs: Vec<EntryChange>,
    npcs_add: Vec<Value>,
    objects: bool,
    sprites: Vec<EntryChange>,
    instances: Vec<EntryChange>,
    grid: Option<Value>,
    cells: Vec<CellChange>,
}

fn read_changes(parent: &Mapping, section: &str, key: &str) -> Checked<Vec<EntryChange>> {
    let mut changes: Vec<EntryChange> = Vec::new();
    let Some(list) = parent.get(section) else {
        return Ok(changes);
    };
    for item in sequence(list, section)? {
        let Some((fields, number)) = item
            .as_mapping()
            .and_then(|fields| Some((fields, fields.get(key)?)))
        else {
            return Err(format!(
                "every change of '{section}' must be a mapping with its '{key}'"
            ));
        };
        let number: i32 = integer(number)?;
        if number < 0 {
            return Err(format!("'{key}' counts from 0, not {number}"));
        }
        if changes.iter().any(|change| change.number == number) {
            return Err(format!("'{key}' {number} of '{section}' is changed twice"));
        }
        changes.push(EntryChange {
            number,
            fields: fields.clone(),
        });
    }
    Ok(changes)
}

fn read_cells(node: &Value) -> Checked<Vec<CellChange>> {
    let mut cells = Vec::new();
    for item in sequence(node, CELLS)? {
        let mapping = expect_keys(
            item,
            "a rectangle of cells",
            &["column", "row", "value"],
            &["width", "height"],
        )?;
        let cell = CellChange {
            column: integer(field(mapping, "column")?)?,
            row: integer(field(mapping, "row")?)?,
            width: optional_integer(mapping, "width")?.unwrap_or(1),
            height: optional_integer(mapping, "height")?.unwrap_or(1),
            value: integer(field(mapping, "value")?)?,
        };
        if cell.width < 1 || cell.height < 1 {
            return Err(format!(
                "a rectangle of cells is at least 1 x 1, not {} x {}",
                cell.width, cell.height
            ));
        }
        let inside = |column: i64, row: i64| {
            let grid = 0..i64::from(GRID_SIZE);
            grid.contains(&column) && grid.contains(&row)
        };
        let (column, row) = (i64::from(cell.column), i64::from(cell.row));
        let last = (
            column + i64::from(cell.width) - 1,
            row + i64::from(cell.height) - 1,
        );
        if !inside(column, row) || !inside(last.0, last.1) {
            return Err(format!(
                "the cells from column {}, row {} ({} x {}) leave the {GRID_SIZE} x {GRID_SIZE} \
                 collision grid",
                cell.column, cell.row, cell.width, cell.height
            ));
        }
        cells.push(cell);
    }
    Ok(cells)
}

/// A whole collision grid, checked as the data's `collision` (readMapCollision).
fn check_grid(grid: &Value) -> Checked<()> {
    let section: CollisionSection =
        serde_yaml_ng::from_value(grid.clone()).map_err(|error| format!("collision: {error}"))?;
    Collision::from_section(&section)
        .map(|_| ())
        .map_err(|error| error.to_string())
}

fn read_patch(root: &Value) -> Checked<MapPatch> {
    let mut patch = MapPatch::default();
    let root = expect_keys(
        root,
        "a map patch",
        &[],
        &[CAMERA, LIGHTS, WARPS, NPCS, NPCS_ADD, OBJECTS, COLLISION],
    )?;
    if let Some(camera) = root.get(CAMERA) {
        let camera = expect_keys(
            camera,
            "the camera of a patch",
            &[],
            &["viewpoint", "reference", "projection"],
        )?;
        patch.camera = Some(camera.clone());
    }
    patch.lights = read_changes(root, LIGHTS, INDEX)?;
    patch.warps = read_changes(root, WARPS, EXIT)?;
    patch.npcs = read_changes(root, NPCS, INDEX)?;
    if let Some(added) = root.get(NPCS_ADD) {
        for npc in sequence(added, NPCS_ADD)? {
            if !npc.is_mapping() {
                return Err(format!("every NPC of '{NPCS_ADD}' must be a mapping"));
            }
            patch.npcs_add.push(npc.clone());
        }
    }
    if let Some(objects) = root.get(OBJECTS) {
        let objects = expect_keys(
            objects,
            "the objects of a patch",
            &[],
            &[SPRITES, INSTANCES],
        )?;
        patch.objects = true;
        patch.sprites = read_changes(objects, SPRITES, INDEX)?;
        patch.instances = read_changes(objects, INSTANCES, INDEX)?;
    }
    if let Some(collision) = root.get(COLLISION) {
        let collision = expect_keys(collision, "the collision of a patch", &[], &[GRID, CELLS])?;
        if let Some(grid) = collision.get(GRID) {
            check_grid(grid)?;
            patch.grid = Some(grid.clone());
        }
        if let Some(cells) = collision.get(CELLS) {
            patch.cells = read_cells(cells)?;
        }
    }
    Ok(patch)
}

/// The place of an exit in the data's warps, by the number at its `exit`.
fn exit_place(warps: &[Value], exit: i32) -> Option<usize> {
    warps.iter().position(|warp| {
        let number = match warp.as_mapping().and_then(|warp| warp.get(EXIT)) {
            Some(Value::Number(number)) => number.as_i64(),
            Some(Value::String(text)) => whole_number(text),
            _ => None,
        };
        number == Some(i64::from(exit))
    })
}

/// The mapping with the fields of a change put over its own, all but the key that names it.
fn put_fields(entry: &mut Value, fields: &Mapping, key: &str) {
    if !entry.is_mapping() {
        *entry = Value::Mapping(Mapping::new());
    }
    let Value::Mapping(entry) = entry else {
        return;
    };
    for (name, value) in fields {
        if name.as_str() != Some(key) {
            entry.insert(name.clone(), value.clone());
        }
    }
}

/// Applies the changes of one section to the list of that name in `parent`.
fn apply_changes(
    parent: &mut Mapping,
    section: &str,
    changes: &[EntryChange],
    key: &str,
) -> Checked<()> {
    let Some(Value::Sequence(items)) = parent.get_mut(section) else {
        return Ok(());
    };
    for change in changes {
        let place = if key == EXIT {
            exit_place(items, change.number)
        } else {
            usize::try_from(change.number)
                .ok()
                .filter(|&place| place < items.len())
        };
        let Some(place) = place else {
            return Err(format!(
                "the map's data has no '{section}' with '{key}' {}",
                change.number
            ));
        };
        put_fields(&mut items[place], &change.fields, key);
    }
    Ok(())
}

/// Puts the patch's whole NPC records after the data's, which keep their places.
fn add_npcs(data: &mut Mapping, added: &[Value]) -> Checked<()> {
    let mut list = match data.get(NPCS) {
        Some(Value::Sequence(items)) => items.clone(),
        _ => Vec::new(),
    };
    let total = list.len() + added.len();
    if total > MOST_NPCS {
        return Err(format!(
            "'{NPCS_ADD}' gives the map {total} NPCs; a map holds at most {MOST_NPCS}"
        ));
    }
    list.extend(added.iter().cloned());
    data.insert(Value::from(NPCS), Value::Sequence(list));
    Ok(())
}

/// Puts a patch over the tree of a map's data, which the data's reader reads afterwards.
fn apply_patch(patch: &MapPatch, data: &mut Mapping) -> Checked<()> {
    if let Some(fields) = &patch.camera
        && let Some(camera) = data.get_mut(CAMERA)
    {
        put_fields(camera, fields, "");
    }
    apply_changes(data, LIGHTS, &patch.lights, INDEX)?;
    apply_changes(data, WARPS, &patch.warps, EXIT)?;
    apply_changes(data, NPCS, &patch.npcs, INDEX)?;
    if !patch.npcs_add.is_empty() {
        add_npcs(data, &patch.npcs_add)?;
    }
    if patch.objects {
        let Some(Value::Mapping(objects)) = data.get_mut(OBJECTS) else {
            return Err("the map's data has no objects to change".to_owned());
        };
        apply_changes(objects, SPRITES, &patch.sprites, INDEX)?;
        apply_changes(objects, INSTANCES, &patch.instances, INDEX)?;
    }
    if let Some(grid) = &patch.grid {
        data.insert(Value::from(COLLISION), grid.clone());
    }
    Ok(())
}

/// Checks a patch on its own: its sections, what each change names (an index, an exit, a rectangle
/// inside the grid) and a whole collision grid. The values of the fields it replaces are checked
/// once applied, by the reader of the data (checkMapPatch).
pub fn check_map_patch(yaml: &str) -> Result<()> {
    let invalid = |message: String| Error::Invalid(format!("{PATCH_CONTEXT}: {message}"));
    let tree: Value = serde_yaml_ng::from_str(yaml).map_err(|error| invalid(error.to_string()))?;
    read_patch(&tree).map(|_| ()).map_err(invalid)
}

/// Parses a map's data and applies the patches to it, bottom to top (patchMapDocument). An index
/// or an exit that the data does not have, or a value that the data's reader refuses once applied,
/// is an error that names the patch's file. The result's `patches` lists the packs, and its
/// `patched_exits` the exits they changed.
pub fn patch_map_document(id: &str, data: &str, patches: &[MapPatchText]) -> Result<MapDocument> {
    let invalid = |message: String| Error::Invalid(format!("map '{id}': {message}"));
    let mut tree: Value =
        serde_yaml_ng::from_str(data).map_err(|error| invalid(format!("map data: {error}")))?;
    // The data on its own first, so that a problem of the data is never blamed on a patch.
    let mut document =
        MapDocument::from_tree(id, &tree).map_err(|error| invalid(format!("map data: {error}")))?;
    let mut cells: Vec<CellChange> = Vec::new();
    let mut patched_exits: Vec<ExitPatch> = Vec::new();
    for text in patches {
        let failed = |message: String| invalid(format!("patch {}: {message}", text.file));
        let patch_tree: Value =
            serde_yaml_ng::from_str(&text.text).map_err(|error| failed(error.to_string()))?;
        let patch = read_patch(&patch_tree)
            .and_then(|patch| {
                let Value::Mapping(data) = &mut tree else {
                    return Err("the map's data is not a mapping".to_owned());
                };
                apply_patch(&patch, data).map(|()| patch)
            })
            .map_err(|message| failed(format!("{PATCH_CONTEXT}: {message}")))?;
        // Read after each patch: the values it gave are checked, and a problem is its own.
        document = MapDocument::from_tree(id, &tree)
            .map_err(|error| failed(format!("map data: {error}")))?;
        if patch.grid.is_some() {
            cells.clear();
        }
        cells.extend(&patch.cells);
        for change in &patch.warps {
            patched_exits.retain(|known| known.exit != change.number);
            patched_exits.push(ExitPatch {
                exit: change.number,
                pack: text.pack.clone(),
                base_rights: text.base_rights,
            });
        }
    }
    for change in &cells {
        for row in change.row..change.row + change.height {
            for column in change.column..change.column + change.width {
                document.collision.set(Cell::new(column, row), change.value);
            }
        }
    }
    patched_exits.sort_by_key(|patch| patch.exit);
    document.patched_exits = patched_exits;
    document.patches = patches.iter().map(|text| text.pack.clone()).collect();
    Ok(document)
}

/// The packs whose patch applies to a map, with the patch's file: `map/<id>/patch` of the pack
/// whose data wins and of every pack above it, bottom to top. A patch below that pack was written
/// for data that no longer wins, so it is left out. None when the map has no data
/// (mapPatchSources).
pub fn map_patch_sources<'a>(vfs: &'a Vfs, map_id: &str) -> Vec<(&'a MountedPack, &'a Path)> {
    let (Ok(data_id), Ok(patch_id)) = (map_data_id(map_id), map_patch_id(map_id)) else {
        return Vec::new();
    };
    let Some((data_pack, _)) = vfs.resolve(&data_id) else {
        return Vec::new();
    };
    let place_of = |pack: &MountedPack| {
        vfs.packs()
            .iter()
            .position(|mounted| mounted.id() == pack.id())
    };
    let floor = place_of(data_pack);
    vfs.sources(&patch_id)
        .into_iter()
        .filter(|pack| place_of(pack) >= floor)
        .filter_map(|pack| Some((pack, pack.file(&patch_id)?)))
        .collect()
}

/// Reads the patches of [`map_patch_sources`].
pub fn read_map_patches(vfs: &Vfs, map_id: &str) -> Result<Vec<MapPatchText>> {
    map_patch_sources(vfs, map_id)
        .into_iter()
        .map(|(pack, file)| {
            let text = std::fs::read_to_string(file)
                .map_err(|error| Error::Invalid(format!("{}: {error}", file.display())))?;
            Ok(MapPatchText {
                pack: pack.id().to_owned(),
                base_rights: pack.has_base_rights(),
                file: file.display().to_string(),
                text,
            })
        })
        .collect()
}

#[cfg(test)]
pub(crate) mod tests;
