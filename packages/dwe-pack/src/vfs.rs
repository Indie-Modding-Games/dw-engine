use std::collections::BTreeMap;
use std::path::{Path, PathBuf};

use crate::{AssetId, Error, Layer, PackManifest, Result};

/// Where a pack comes from: the engine's own folders (content, team packs) or a mods folder.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum PackOrigin {
    Mod,
    Engine,
}

/// Only the engine's own packs of the base layer have the base's rights: adding table entries
/// without a namespace and giving them their index.
pub fn has_base_rights(origin: PackOrigin, layer: Layer) -> bool {
    origin == PackOrigin::Engine && layer == Layer::Base
}

/// A pack folder to mount.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct PackLocation {
    pub root: PathBuf,
    pub origin: PackOrigin,
}

/// A mounted pack: its manifest and its files by asset id.
#[derive(Clone, Debug)]
pub struct MountedPack {
    pub manifest: PackManifest,
    pub root: PathBuf,
    pub origin: PackOrigin,
    files: BTreeMap<AssetId, PathBuf>,
}

impl MountedPack {
    /// Reads a pack folder: its manifest and every file, which must give a valid asset id.
    pub fn read(location: &PackLocation) -> Result<Self> {
        let manifest = PackManifest::read(&location.root)?;
        let mut files = BTreeMap::new();
        list_files(&location.root, &location.root, &mut files)?;
        Ok(Self {
            manifest,
            root: location.root.clone(),
            origin: location.origin,
            files,
        })
    }

    pub fn id(&self) -> &str {
        &self.manifest.id
    }

    pub fn has_base_rights(&self) -> bool {
        has_base_rights(self.origin, self.manifest.layer)
    }

    /// The file of an asset in this pack, or None.
    pub fn file(&self, id: &AssetId) -> Option<&Path> {
        self.files.get(id).map(PathBuf::as_path)
    }

    pub fn ids(&self) -> impl Iterator<Item = &AssetId> {
        self.files.keys()
    }
}

/// The pack-root folder of species folders, which are no assets (VirtualFileSystem.hpp).
const PACK_SPECIES_PREFIX: &str = "species/";

/// Lists a pack's files by id, skipping `pack.yaml` and the species folder at the root and anything
/// whose name starts with a dot. Symbolic links are errors: a pack never reads outside its folder.
fn list_files(root: &Path, folder: &Path, files: &mut BTreeMap<AssetId, PathBuf>) -> Result<()> {
    let entries = std::fs::read_dir(folder).map_err(|error| Error::io(folder, error))?;
    let mut paths = Vec::new();
    for entry in entries {
        paths.push(entry.map_err(|error| Error::io(folder, error))?.path());
    }
    paths.sort();
    for path in paths {
        let name = path.file_name().and_then(|n| n.to_str()).unwrap_or("");
        if name.starts_with('.') {
            continue;
        }
        let metadata = std::fs::symlink_metadata(&path).map_err(|error| Error::io(&path, error))?;
        if metadata.file_type().is_symlink() {
            return Err(Error::invalid(format!(
                "{}: symbolic links are not allowed in a pack",
                path.display()
            )));
        }
        if metadata.is_dir() {
            list_files(root, &path, files)?;
            continue;
        }
        let relative = path
            .strip_prefix(root)
            .map_err(|_| Error::invalid(format!("{} is outside its pack", path.display())))?;
        let relative: Vec<_> = relative
            .components()
            .map(|part| part.as_os_str().to_string_lossy().into_owned())
            .collect();
        let relative = relative.join("/");
        if relative == "pack.yaml" || relative.starts_with(PACK_SPECIES_PREFIX) {
            continue;
        }
        let id = AssetId::of_file(&relative)
            .map_err(|error| Error::invalid(format!("{}: {error}", root.display())))?;
        if let Some(other) = files.get(&id) {
            return Err(Error::invalid(format!(
                "'{}' and '{relative}' both give the asset id '{id}'",
                other.display()
            )));
        }
        files.insert(id, path);
    }
    Ok(())
}

/// The packs of a content set stacked as the engine stacks them (virtual_file_system.cpp): by
/// layer, then priority, then dependencies inside a tie, then id. The highest pack that has an id
/// wins it.
#[derive(Clone, Debug, Default)]
pub struct Vfs {
    /// From the bottom of the stack up.
    packs: Vec<MountedPack>,
    /// Each id's packs, as indices into `packs`, from the bottom up.
    sources: BTreeMap<AssetId, Vec<usize>>,
}

impl Vfs {
    pub fn mount(locations: &[PackLocation]) -> Result<Self> {
        let packs = locations
            .iter()
            .map(MountedPack::read)
            .collect::<Result<Vec<_>>>()?;
        Self::from_packs(packs)
    }

    /// Stacks packs already read, checking ids and dependencies.
    pub fn from_packs(mut packs: Vec<MountedPack>) -> Result<Self> {
        packs.sort_by(|a, b| a.manifest.id.cmp(&b.manifest.id));
        if let Some(pair) = packs.windows(2).find(|pair| pair[0].id() == pair[1].id()) {
            return Err(Error::invalid(format!(
                "pack '{}' is mounted twice: from '{}' and '{}'",
                pair[0].id(),
                pair[0].root.display(),
                pair[1].root.display()
            )));
        }
        check_dependencies(&packs)?;
        check_cycles(&packs)?;
        let packs = stack(packs);
        let mut sources: BTreeMap<AssetId, Vec<usize>> = BTreeMap::new();
        for (index, pack) in packs.iter().enumerate() {
            for id in pack.ids() {
                sources.entry(id.clone()).or_default().push(index);
            }
        }
        Ok(Self { packs, sources })
    }

    /// The packs from the bottom of the stack up.
    pub fn packs(&self) -> &[MountedPack] {
        &self.packs
    }

    /// The pack that wins an id and its file, or None.
    pub fn resolve(&self, id: &AssetId) -> Option<(&MountedPack, &Path)> {
        let pack = &self.packs[*self.sources.get(id)?.last()?];
        Some((pack, pack.file(id)?))
    }

    /// The bytes of the file that wins an id.
    pub fn read(&self, id: &AssetId) -> Result<Vec<u8>> {
        let (_, file) = self
            .resolve(id)
            .ok_or_else(|| Error::invalid(format!("no pack has the asset '{id}'")))?;
        std::fs::read(file).map_err(|error| Error::io(file, error))
    }

    /// The text of the file that wins an id.
    pub fn read_text(&self, id: &AssetId) -> Result<String> {
        let bytes = self.read(id)?;
        String::from_utf8(bytes).map_err(|_| Error::invalid(format!("asset '{id}' is not UTF-8")))
    }

    pub fn contains(&self, id: &AssetId) -> bool {
        self.sources.contains_key(id)
    }

    /// Every id, sorted.
    pub fn ids(&self) -> impl Iterator<Item = &AssetId> {
        self.sources.keys()
    }

    /// The ids that start with a prefix, sorted.
    pub fn ids_with_prefix<'a>(
        &'a self,
        prefix: &'a str,
    ) -> impl Iterator<Item = &'a AssetId> + 'a {
        self.sources
            .range(AssetId::unchecked(prefix)..)
            .map(|(id, _)| id)
            .take_while(move |id| id.as_str().starts_with(prefix))
    }

    /// Every pack that has an id, from the bottom up.
    pub fn sources(&self, id: &AssetId) -> Vec<&MountedPack> {
        self.sources
            .get(id)
            .map(|indices| indices.iter().map(|&index| &self.packs[index]).collect())
            .unwrap_or_default()
    }

    /// The ids more than one pack has, to see what overrides what.
    pub fn overridden_ids(&self) -> Vec<&AssetId> {
        self.sources
            .iter()
            .filter(|(_, packs)| packs.len() > 1)
            .map(|(id, _)| id)
            .collect()
    }
}

fn index_of(packs: &[MountedPack], id: &str) -> Option<usize> {
    packs.iter().position(|pack| pack.id() == id)
}

fn check_dependencies(packs: &[MountedPack]) -> Result<()> {
    for pack in packs {
        for dependency in &pack.manifest.dependencies {
            let Some(found) = index_of(packs, &dependency.id).map(|index| &packs[index]) else {
                return Err(Error::invalid(format!(
                    "pack '{}' needs '{}', which is not mounted",
                    pack.id(),
                    dependency.id
                )));
            };
            if found.manifest.version < dependency.min_version {
                return Err(Error::invalid(format!(
                    "pack '{}' needs '{}' {} or newer, but {} is mounted",
                    pack.id(),
                    found.id(),
                    dependency.min_version,
                    found.manifest.version
                )));
            }
            if found.manifest.layer > pack.manifest.layer {
                return Err(Error::invalid(format!(
                    "pack '{}' ({}) cannot depend on '{}', which is in the higher layer {}",
                    pack.id(),
                    pack.manifest.layer.name(),
                    found.id(),
                    found.manifest.layer.name()
                )));
            }
        }
    }
    Ok(())
}

fn check_cycles(packs: &[MountedPack]) -> Result<()> {
    #[derive(Clone, Copy, PartialEq)]
    enum Mark {
        New,
        Open,
        Done,
    }
    fn visit(
        packs: &[MountedPack],
        index: usize,
        marks: &mut [Mark],
        path: &mut Vec<usize>,
    ) -> Result<()> {
        marks[index] = Mark::Open;
        path.push(index);
        for dependency in &packs[index].manifest.dependencies {
            let Some(next) = index_of(packs, &dependency.id) else {
                continue;
            };
            match marks[next] {
                Mark::Open => {
                    let start = path.iter().position(|&at| at == next).unwrap_or(0);
                    let cycle: Vec<_> = path[start..].iter().map(|&at| packs[at].id()).collect();
                    return Err(Error::invalid(format!(
                        "dependency cycle: {} -> {}",
                        cycle.join(" -> "),
                        dependency.id
                    )));
                }
                Mark::New => visit(packs, next, marks, path)?,
                Mark::Done => {}
            }
        }
        path.pop();
        marks[index] = Mark::Done;
        Ok(())
    }
    let mut marks = vec![Mark::New; packs.len()];
    for index in 0..packs.len() {
        if marks[index] == Mark::New {
            visit(packs, index, &mut marks, &mut Vec::new())?;
        }
    }
    Ok(())
}

/// Orders packs sorted by id from the bottom of the stack up: by layer, then priority; the packs
/// of a tie go after the packs of the tie they depend on, and otherwise by id.
fn stack(mut packs: Vec<MountedPack>) -> Vec<MountedPack> {
    let key = |pack: &MountedPack| (pack.manifest.layer, pack.manifest.priority);
    packs.sort_by_key(key);
    let mut stacked = Vec::with_capacity(packs.len());
    let mut rest = packs.into_iter().peekable();
    while let Some(first) = rest.next() {
        let mut group = vec![first];
        while rest.peek().is_some_and(|next| key(next) == key(&group[0])) {
            group.extend(rest.next());
        }
        let mut placed = vec![false; group.len()];
        let mut order = Vec::with_capacity(group.len());
        // Without cycles, every round places one pack.
        while order.len() < group.len() {
            let next = (0..group.len()).find(|&index| {
                !placed[index]
                    && group[index].manifest.dependencies.iter().all(|dependency| {
                        index_of(&group, &dependency.id).is_none_or(|at| placed[at])
                    })
            });
            let Some(next) = next else { break };
            placed[next] = true;
            order.push(next);
        }
        let mut slots: Vec<Option<MountedPack>> = group.into_iter().map(Some).collect();
        stacked.extend(order.into_iter().filter_map(|index| slots[index].take()));
    }
    stacked
}

#[cfg(test)]
mod tests;
