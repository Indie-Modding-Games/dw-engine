//! The file changes a plan makes, and the table and text assets they change.

use super::*;

/// Carries out a plan: writes each file atomically, copies, then removes.
pub fn apply_ops(ops: &[FileOp]) -> std::io::Result<()> {
    for op in ops {
        match op {
            FileOp::Write { path, bytes } => write_atomically(path, bytes)?,
            FileOp::Copy { from, to } => {
                if let Some(folder) = to.parent() {
                    std::fs::create_dir_all(folder)?;
                }
                std::fs::copy(from, to)?;
            }
            FileOp::Remove(_) => {}
        }
    }
    for op in ops {
        if let FileOp::Remove(path) = op {
            match std::fs::remove_file(path) {
                Err(error) if error.kind() != std::io::ErrorKind::NotFound => return Err(error),
                _ => {}
            }
            remove_empty_folders(path.parent());
        }
    }
    Ok(())
}

fn write_atomically(path: &Path, bytes: &[u8]) -> std::io::Result<()> {
    if let Some(folder) = path.parent() {
        std::fs::create_dir_all(folder)?;
    }
    let mut temporary = path.as_os_str().to_owned();
    temporary.push(".tmp");
    let temporary = PathBuf::from(temporary);
    std::fs::write(&temporary, bytes)?;
    std::fs::rename(&temporary, path)
}

/// Removes a map's folders as they empty, up to `map/`.
fn remove_empty_folders(mut folder: Option<&Path>) {
    while let Some(current) = folder {
        if current.file_name().is_some_and(|name| name == "map") {
            break;
        }
        if std::fs::remove_dir(current).is_err() {
            break;
        }
        folder = current.parent();
    }
}
/// Copies a map's backgrounds and textures (with their metadata) into a folder.
pub(super) fn copy_images_of(vfs: &Vfs, map: &str, folder: &Path) -> Vec<FileOp> {
    let source = map_folder(map);
    vfs.ids_with_prefix(&source)
        .filter(|asset| {
            let rest = &asset.as_str()[source.len()..];
            (rest.starts_with("background_") && !rest.contains('/'))
                || rest.starts_with("texture8/")
                || rest.starts_with("texture4/")
        })
        .filter_map(|asset| {
            let (_, file) = vfs.resolve(asset)?;
            let rest = &asset.as_str()[source.len()..];
            let extension = file
                .extension()
                .map(|extension| format!(".{}", extension.to_string_lossy()))
                .unwrap_or_default();
            Some(FileOp::Copy {
                from: file.to_path_buf(),
                to: folder.join(format!("{rest}{extension}")),
            })
        })
        .collect()
}
pub(super) fn table_asset() -> AssetId {
    AssetId::parse(MAP_TABLE_ID).expect("data/maps is an asset id")
}

pub(super) fn read_yaml(file: &Path) -> Result<Value> {
    let text = std::fs::read_to_string(file)
        .map_err(|error| Error::Invalid(format!("{}: {error}", file.display())))?;
    serde_yaml_ng::from_str(&text)
        .map_err(|error| Error::Invalid(format!("{}: {error}", file.display())))
}

/// Changes the `maps` list of the target's own `data/maps` (made when it has none).
pub(super) fn table_op(
    target: &MountedPack,
    change: impl FnOnce(&mut Vec<Value>) -> Result<()>,
) -> Result<FileOp> {
    let file = target.file(&table_asset()).map(Path::to_path_buf);
    let mut own = match &file {
        Some(file) => read_yaml(file)?,
        None => Value::Mapping(Mapping::new()),
    };
    let maps = own
        .as_mapping_mut()
        .ok_or_else(|| Error::Invalid("data/maps is not a mapping".to_owned()))?
        .entry("maps".into())
        .or_insert_with(|| Value::Sequence(Vec::new()));
    let Some(maps) = maps.as_sequence_mut() else {
        return Err(Error::Invalid("data/maps: maps is not a list".to_owned()));
    };
    change(maps)?;
    let text = serde_yaml_ng::to_string(&own).map_err(|error| Error::Invalid(error.to_string()))?;
    Ok(FileOp::Write {
        path: file.unwrap_or_else(|| target.root.join(format!("{MAP_TABLE_ID}.yaml"))),
        bytes: text.into_bytes(),
    })
}

/// The target's own text table of its added entries in a language: `text/<language>/<pack>`.
fn texts_asset(target: &MountedPack, language: &str) -> Result<AssetId> {
    Ok(AssetId::parse(&format!("text/{language}/{}", target.id()))?)
}

fn read_texts(file: Option<&Path>) -> Result<BTreeMap<String, String>> {
    let Some(file) = file else {
        return Ok(BTreeMap::new());
    };
    match read_yaml(file)? {
        Value::Null => Ok(BTreeMap::new()),
        value => serde_yaml_ng::from_value(value)
            .map_err(|error| Error::Invalid(format!("{}: {error}", file.display()))),
    }
}

pub(super) fn texts_op(
    target: &MountedPack,
    language: &str,
    change: impl FnOnce(&mut BTreeMap<String, String>),
) -> Result<FileOp> {
    let id = texts_asset(target, language)?;
    let file = target.file(&id).map(Path::to_path_buf);
    let mut texts = read_texts(file.as_deref())?;
    change(&mut texts);
    let text =
        serde_yaml_ng::to_string(&texts).map_err(|error| Error::Invalid(error.to_string()))?;
    Ok(FileOp::Write {
        path: file.unwrap_or_else(|| target.root.join(format!("{}.yaml", id.as_str()))),
        bytes: text.into_bytes(),
    })
}

/// The same for a table the target already has; nothing when it has none.
pub(super) fn texts_op_if_any(
    target: &MountedPack,
    language: &str,
    change: impl FnOnce(&mut BTreeMap<String, String>),
) -> Result<Option<FileOp>> {
    if target.file(&texts_asset(target, language)?).is_none() {
        return Ok(None);
    }
    texts_op(target, language, change).map(Some)
}
