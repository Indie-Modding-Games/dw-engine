//! Renaming and deleting a map the target pack added, with its files, its table entry,
//! its names and the exits that lead to it.

use super::*;

/// Plans removing a map the pack added: its folder's files, its entry and its names. Whoever
/// calls it checks first that nothing leads to the map.
pub fn plan_delete_map(target: &MountedPack, id: &str) -> Result<MapFilesPlan> {
    let name = own_name(target, id)?;
    let mut ops: Vec<FileOp> = own_files(target, id)
        .into_iter()
        .map(|(_, file)| FileOp::Remove(file))
        .collect();
    ops.push(table_op(target, |maps| {
        maps.retain(|entry| entry.get("id").and_then(Value::as_str) != Some(id));
        Ok(())
    })?);
    for language in NAME_LANGUAGES {
        if let Some(op) = texts_op_if_any(target, language, |texts| {
            texts.remove(&name_key(&name));
        })? {
            ops.push(op);
        }
    }
    Ok(MapFilesPlan {
        id: id.to_owned(),
        ops,
        document: None,
    })
}

/// Plans renaming a map the pack added: its files move to the new folder, its entry and its names
/// take the new id, and the exits of the pack's own maps that lead to it follow. Whoever calls it
/// checks first that no other pack leads to the map.
pub fn plan_rename_map(
    vfs: &Vfs,
    table: &MapTable,
    target: &MountedPack,
    id: &str,
    new_name: &str,
) -> Result<MapFilesPlan> {
    let name = own_name(target, id)?;
    if !is_map_name(new_name) {
        return Err(Error::Invalid(format!("'{new_name}' is not a map name")));
    }
    let new_id = added_map_id(target.id(), new_name);
    if table.find(&new_id).is_some() || vfs.contains(&map_data_id(&new_id)?) {
        return Err(Error::Invalid(format!("the map '{new_id}' already exists")));
    }
    let old_folder = map_folder(id);
    let new_folder = target.root.join(map_folder(&new_id));
    let mut ops = Vec::new();
    for (asset, file) in own_files(target, id) {
        let rest = &asset.as_str()[old_folder.len()..];
        let extension = file
            .extension()
            .map(|extension| format!(".{}", extension.to_string_lossy()))
            .unwrap_or_default();
        ops.push(FileOp::Copy {
            from: file.clone(),
            to: new_folder.join(format!("{rest}{extension}")),
        });
        ops.push(FileOp::Remove(file));
    }
    ops.push(table_op(target, |maps| {
        for entry in maps.iter_mut() {
            if entry.get("id").and_then(Value::as_str) == Some(id) {
                entry["id"] = Value::from(new_id.clone());
            }
        }
        Ok(())
    })?);
    for language in NAME_LANGUAGES {
        if let Some(op) = texts_op_if_any(target, language, |texts| {
            if let Some(text) = texts.remove(&name_key(&name)) {
                texts.insert(name_key(new_name), text);
            }
        })? {
            ops.push(op);
        }
    }
    ops.extend(retarget_own_exits(target, id, &new_id)?);
    Ok(MapFilesPlan {
        id: new_id,
        ops,
        document: None,
    })
}
/// The name of a map the pack added, or an error if the pack did not add it.
fn own_name(target: &MountedPack, id: &str) -> Result<String> {
    let content = ContentId::parse(id)?;
    if !content.is_namespaced()
        || content.pack_namespace() != target.id()
        || !own_maps(target).iter().any(|own| own == id)
    {
        return Err(Error::Invalid(format!(
            "the pack '{}' did not add the map '{id}': only maps a pack added can be renamed or deleted there",
            target.id()
        )));
    }
    Ok(content.name().to_owned())
}

/// The target's files of a map's folder, by asset id.
fn own_files(target: &MountedPack, id: &str) -> Vec<(AssetId, PathBuf)> {
    let folder = map_folder(id);
    target
        .ids()
        .filter(|asset| asset.as_str().starts_with(&folder))
        .filter_map(|asset| Some((asset.clone(), target.file(asset)?.to_path_buf())))
        .collect()
}
/// Makes the exits of the target's own map data and patches that lead to `old` lead to `new`.
fn retarget_own_exits(target: &MountedPack, old: &str, new: &str) -> Result<Vec<FileOp>> {
    let mut ops = Vec::new();
    let renamed = map_folder(old);
    for asset in target.ids() {
        let text = asset.as_str();
        let is_map_file = text.starts_with("map/")
            && (text.ends_with("/data") || text.ends_with("/patch"))
            && !text.starts_with(&renamed);
        let Some(file) = is_map_file.then(|| target.file(asset)).flatten() else {
            continue;
        };
        let mut tree = read_yaml(file)?;
        let Some(warps) = tree.get_mut("warps").and_then(Value::as_sequence_mut) else {
            continue;
        };
        let mut changed = false;
        for warp in warps {
            if warp.get("target_map_id").and_then(Value::as_str) == Some(old) {
                warp["target_map_id"] = Value::from(new);
                changed = true;
            }
        }
        if changed {
            ops.push(FileOp::Write {
                path: file.to_path_buf(),
                bytes: crate::emit::to_yaml(&tree).into_bytes(),
            });
        }
    }
    Ok(ops)
}
