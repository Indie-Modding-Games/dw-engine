//! Maps a pack adds (apps/docs/modding/new-maps.md): what to write so that the game finds a new
//! map, and the same to rename or delete one the pack added.
//!
//! A pack's map is `<pack>:<name>`. The game needs three things (apps/docs/formats/maps.md, "En el
//! motor"): its data, `map/<pack>/<name>/data`; its entry in the pack's `data/maps`, which the
//! engine numbers after the original's maps; and a background, in its own folder or in the folder
//! of the map its data names in `assets_from`. Its name is the text `<pack>.map_names.<name>` of
//! `text/<language>/<pack>`.

use std::collections::BTreeMap;
use std::io::Cursor;
use std::path::{Path, PathBuf};

use dwe_pack::{AssetId, ContentId, MAP_COMPOSITION, MountedPack, Vfs};
use glam::IVec2;
use serde_yaml_ng::{Mapping, Value};

use crate::camera::{MapCamera, TILE_SIZE};
use crate::collision::{BLOCKED_BIT, Collision, FREE};
use crate::document::{ASSETS_FROM, CameraSetup, MapDocument, RawVec3, Tiles, Warp};
use crate::load::{MAP_TABLE_ID, load_map, map_data_id, map_folder};
use crate::places::{maps_list, read_own_table, read_yaml};
use crate::save::{DATA_FILE, write_atomically};
use crate::table::MapTable;
use crate::triggers::{TriggerBand, TriggerBands};
use crate::world::{self, Cell, GRID_SIZE};
use crate::{Error, Result};

mod blank;
mod connect;
mod files;
mod manage;

use blank::{
    blank_document, blank_entry, check_tiles, checker_background, composed_entry, user_background,
};
use connect::{clear_exits, connect_exit};
use files::{copy_images_of, table_asset, table_op, texts_op, texts_op_if_any};

pub use connect::place_door;
pub use files::apply_ops;
pub use manage::{plan_delete_map, plan_rename_map};

/// The most tiles of 128 x 128 pixels a background may have (the original reserves 35).
pub const MOST_TILES: i32 = 35;
/// The languages a new map's name is written in. The editor is in Spanish; English gets the same
/// text until someone translates it, so the game never shows the raw key.
pub const NAME_LANGUAGES: [&str; 2] = ["es", "en"];
/// The block of a pack's text table that names its maps (localization::addedMapNameKey).
pub const MAP_NAMES_BLOCK: &str = "map_names";
/// The exits a map has, used or not.
const EXIT_COUNT: i32 = 10;
/// A blank map's camera: high above the ground's centre, looking down and north, as the example
/// mod's map (packages/testing/mods/example_mod).
const BLANK_CAMERA: CameraSetup = CameraSetup {
    viewpoint: RawVec3 {
        x: 0,
        y: -4301,
        z: -5973,
    },
    reference: RawVec3 {
        x: 0,
        y: 0,
        z: -256,
    },
    projection: 1813,
};

/// The flags of a blank map's entry: a fixed time of day (one background), no sound bank bits.
const BLANK_FLAGS: i64 = 0x40;
/// The two greys of a generated background: squares of this many pixels.
const CHECKER: u32 = 32;
const CHECKER_COLORS: [[u8; 3]; 2] = [[96, 104, 96], [120, 128, 120]];

/// What a new map starts from.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Template {
    /// A copy of a map of the stack as the game loads it (with its patches): camera, lights,
    /// collision, exits and NPCs. Its images are referenced (`assets_from`) unless `copy_images`.
    /// Without `keep_exits` the exits lead nowhere and their trigger cells are freed.
    Copy {
        from: String,
        copy_images: bool,
        keep_exits: bool,
    },
    /// An empty map: a background of `width` x `height` tiles from a PNG of the user's (its size
    /// gives the tiles), or a generated grey one; every cell the camera does not show is a wall.
    Blank {
        width: i32,
        height: i32,
        image: Option<PathBuf>,
    },
}

/// A new map: the name after the pack's namespace, its shown name, the place name of the original
/// it is filed under (its area: `loading_name`, an index of `map_names`) and what it starts from.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct NewMap {
    pub name: String,
    pub title: String,
    pub loading_name: i32,
    pub template: Template,
    /// An exit of the new map that leads to an exit of another map (whoever writes the map makes
    /// that exit lead back).
    pub connect: Option<Connection>,
}

/// The new map's `own_exit` leads to `exit` of `map`. When the template leaves that exit without
/// trigger cells, the plan puts two on the ground the camera shows nearest to it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Connection {
    pub map: String,
    pub exit: i32,
    pub own_exit: i32,
}

/// A file a plan writes, copies or removes.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum FileOp {
    Write { path: PathBuf, bytes: Vec<u8> },
    Copy { from: PathBuf, to: PathBuf },
    Remove(PathBuf),
}

/// What a new map, a rename or a delete writes.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct MapFilesPlan {
    /// The map's id after the plan (`pack:name`).
    pub id: String,
    pub ops: Vec<FileOp>,
    /// The new map's document, as written.
    pub document: Option<MapDocument>,
}

/// Whether a name may follow a pack's namespace: 1 to 64 of `a-z`, `0-9` and `_`.
pub fn is_map_name(name: &str) -> bool {
    (1..=64).contains(&name.len())
        && name
            .bytes()
            .all(|byte| byte.is_ascii_lowercase() || byte.is_ascii_digit() || byte == b'_')
}

/// The id a pack gives a map it adds.
pub fn added_map_id(pack: &str, name: &str) -> String {
    format!("{pack}:{name}")
}

/// The text key of a pack's map's name, without the table (`map_names.<name>`).
pub fn name_key(name: &str) -> String {
    format!("{MAP_NAMES_BLOCK}.{name}")
}

/// Plans a new map in a pack: its data, its entry and its name, and its images when it has its
/// own. Fails on a name that is taken or not valid, an area the table does not have, or a
/// template the stack cannot load.
pub fn plan_new_map(
    vfs: &Vfs,
    table: &MapTable,
    bands: &TriggerBands,
    target: &MountedPack,
    new: &NewMap,
) -> Result<MapFilesPlan> {
    let id = check_new_map(vfs, table, target, new)?;
    let folder = target.root.join(map_folder(&id));
    let mut ops = Vec::new();
    let (mut document, mut entry) = match &new.template {
        Template::Copy {
            from,
            copy_images,
            keep_exits,
        } => {
            let mut document = load_map(vfs, from)?;
            let images = document.assets_map().to_owned();
            if *copy_images {
                document.source.remove(ASSETS_FROM);
                ops.extend(copy_images_of(vfs, &images, &folder));
            } else {
                document
                    .source
                    .insert(Value::from(ASSETS_FROM), Value::from(images));
            }
            if !keep_exits {
                let kept = new.connect.as_ref().map(|connection| connection.own_exit);
                clear_exits(&mut document, bands, kept);
            }
            (document, composed_entry(vfs, from)?)
        }
        Template::Blank {
            width,
            height,
            image,
        } => {
            let tiles = blank_background(*width, *height, image.as_deref(), &folder, &mut ops)?;
            (blank_document(vfs, table, tiles)?, blank_entry())
        }
    };
    document.id = id.clone();
    if let Some(connection) = &new.connect {
        connect_exit(vfs, table, bands, &mut document, connection)?;
    }
    entry.insert("id".into(), Value::from(id.clone()));
    entry.insert("loading_name".into(), Value::from(new.loading_name));
    entry.insert("has_npcs".into(), Value::from(!document.npcs.is_empty()));
    let written = write_new_map(target, new, &id, &folder, &document, entry, &mut ops)?;
    Ok(MapFilesPlan {
        id,
        ops,
        document: Some(written),
    })
}

/// The new map's id, once its name, title and place name are good and the id is free.
fn check_new_map(
    vfs: &Vfs,
    table: &MapTable,
    target: &MountedPack,
    new: &NewMap,
) -> Result<String> {
    let invalid = |message: String| Err(Error::Invalid(message));
    if !is_map_name(&new.name) {
        return invalid(format!(
            "'{}' is not a map name: 1 to 64 of a-z, 0-9 and _",
            new.name
        ));
    }
    let id = added_map_id(target.id(), &new.name);
    if table.find(&id).is_some() || vfs.contains(&map_data_id(&id)?) {
        return invalid(format!("the map '{id}' already exists"));
    }
    if new.title.trim().is_empty() {
        return invalid("a new map needs a name".to_owned());
    }
    if usize::try_from(new.loading_name).map_or(true, |area| area >= table.map_names.len()) {
        return invalid(format!("there is no place name {}", new.loading_name));
    }
    Ok(id)
}

/// A blank map's background: the picture given, or a checker of the size asked; returns its
/// size in tiles.
fn blank_background(
    width: i32,
    height: i32,
    image: Option<&Path>,
    folder: &Path,
    ops: &mut Vec<FileOp>,
) -> Result<IVec2> {
    let (tiles, png) = match image {
        Some(file) => user_background(file)?,
        None => {
            let tiles = IVec2::new(width, height);
            check_tiles(tiles)?;
            (tiles, checker_background(tiles))
        }
    };
    ops.push(FileOp::Write {
        path: folder.join("background_day.png"),
        bytes: png,
    });
    Ok(tiles)
}

/// The map's data, its table entry and its name in every language; returns the document as the
/// game reads it back.
fn write_new_map(
    target: &MountedPack,
    new: &NewMap,
    id: &str,
    folder: &Path,
    document: &MapDocument,
    entry: Mapping,
    ops: &mut Vec<FileOp>,
) -> Result<MapDocument> {
    let text = document.to_yaml();
    // What is written must read back as the game reads it.
    let written = MapDocument::parse(id, &text)?;
    ops.push(FileOp::Write {
        path: folder.join(DATA_FILE),
        bytes: text.into_bytes(),
    });
    ops.push(table_op(target, |maps| {
        maps.push(Value::Mapping(entry));
        Ok(())
    })?);
    for language in NAME_LANGUAGES {
        ops.push(texts_op(target, language, |texts| {
            texts.insert(name_key(&new.name), new.title.trim().to_owned());
        })?);
    }
    Ok(written)
}

/// The maps a pack added itself: the namespaced entries of its own `data/maps`.
pub fn own_maps(target: &MountedPack) -> Vec<String> {
    let Some(file) = target.file(&table_asset()) else {
        return Vec::new();
    };
    let Ok(value) = read_yaml(file) else {
        return Vec::new();
    };
    let prefix = format!("{}:", target.id());
    value
        .get("maps")
        .and_then(Value::as_sequence)
        .into_iter()
        .flatten()
        .filter_map(|entry| entry.get("id").and_then(Value::as_str))
        .filter(|id| id.starts_with(&prefix))
        .map(str::to_owned)
        .collect()
}

#[cfg(test)]
mod tests;
