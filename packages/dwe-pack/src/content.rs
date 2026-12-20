use std::path::{Path, PathBuf};
use std::slice;

use crate::{Error, MountedPack, PackLocation, PackOrigin, Result, Vfs, find::find_packs};

/// The folder name of a content folder's extra packs, and the folder name of the team's game pack.
const PACKS_FOLDER: &str = "packs";
const GAME_PACK_NAME: &str = "game";

/// The folders the game mounts (content/game_content.hpp): the content folder and its `packs/`,
/// the team's packs when those have no game pack, and the mods folders.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct GameFolders {
    pub content: PathBuf,
    /// The team's packs (the source tree's `packages/content/packs`), mounted when the content folder has
    /// no game pack.
    pub team_packs: Option<PathBuf>,
    pub mods: Vec<PathBuf>,
}

/// A mod that mounting left out, and why.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SkippedMod {
    pub path: PathBuf,
    pub reason: String,
}

/// The mounted content: the stack and what was left out.
#[derive(Debug)]
pub struct GameContent {
    pub vfs: Vfs,
    pub skipped_mods: Vec<SkippedMod>,
    /// `.pak` archives found but not read: the tools read pack folders only.
    pub archives: Vec<PathBuf>,
}

impl GameContent {
    /// Mounts the game's own packs, which must all mount, and then each mod that can: a mod
    /// with a broken manifest, a missing dependency or an engine layer is left out with its
    /// reason, as the game does.
    pub fn mount(folders: &GameFolders) -> Result<Self> {
        let mut mounting = Mounting::default();
        let packs = mounting
            .game_packs(folders)?
            .into_iter()
            .map(|root| {
                MountedPack::read(&PackLocation {
                    root,
                    origin: PackOrigin::Engine,
                })
            })
            .collect::<Result<Vec<_>>>()?;
        // The game's own packs must all mount.
        let game = Vfs::from_packs(packs.clone())?;
        let mods = mounting.read_mods(&folders.mods);
        let vfs = mounting.stack_mods(&packs, mods).unwrap_or(game);
        mounting.archives.sort();
        Ok(Self {
            vfs,
            skipped_mods: mounting.skipped_mods,
            archives: mounting.archives,
        })
    }
}

/// What mounting found on the way: the archives it does not read and the mods it left out.
#[derive(Default)]
struct Mounting {
    archives: Vec<PathBuf>,
    skipped_mods: Vec<SkippedMod>,
}

impl Mounting {
    /// The roots of the game's own packs: the content folder's, its `packs/`, and the team's
    /// when the content has no game pack.
    fn game_packs(&mut self, folders: &GameFolders) -> Result<Vec<PathBuf>> {
        let mut packs = self.find(&folders.content)?;
        let extra = folders.content.join(PACKS_FOLDER);
        if extra.is_dir() {
            packs.extend(self.find(&extra)?);
        }
        let has_game_pack = packs
            .iter()
            .any(|pack| pack.file_name().is_some_and(|name| name == GAME_PACK_NAME));
        if !has_game_pack && let Some(team) = &folders.team_packs {
            packs.extend(self.find(team)?);
        }
        if packs.is_empty() {
            return Err(Error::invalid(format!(
                "{} has no pack (a folder with a pack.yaml)",
                folders.content.display()
            )));
        }
        Ok(packs)
    }

    fn find(&mut self, folder: &Path) -> Result<Vec<PathBuf>> {
        let found = find_packs(folder)?;
        self.archives.extend(found.archives);
        Ok(found.packs)
    }

    /// The mods of the mods folders that read; the rest are left out with their reason.
    fn read_mods(&mut self, folders: &[PathBuf]) -> Vec<MountedPack> {
        let mut roots = Vec::new();
        for folder in folders {
            match self.find(folder) {
                Ok(found) => roots.extend(found),
                Err(error) => self.skip(folder.clone(), error.to_string()),
            }
        }
        roots
            .into_iter()
            .filter_map(|root| self.read_mod(root))
            .collect()
    }

    fn read_mod(&mut self, root: PathBuf) -> Option<MountedPack> {
        let location = PackLocation {
            root: root.clone(),
            origin: PackOrigin::Mod,
        };
        let reason = match MountedPack::read(&location) {
            Ok(pack) if pack.manifest.layer.is_engine_layer() => format!(
                "mod '{}' declares the layer {}, which only the engine's packs use",
                pack.id(),
                pack.manifest.layer.name()
            ),
            Ok(pack) => return Some(pack),
            Err(error) => error.to_string(),
        };
        self.skip(root, reason);
        None
    }

    fn skip(&mut self, path: PathBuf, reason: String) {
        self.skipped_mods.push(SkippedMod { path, reason });
    }

    /// The game's packs with the mods. A mod that breaks the stack (a missing dependency, a
    /// repeated id) is left out on its own and the others still mount, until every remaining
    /// mod mounts. None when every mod was left out.
    fn stack_mods(&mut self, packs: &[MountedPack], mut mods: Vec<MountedPack>) -> Option<Vfs> {
        loop {
            let error = match Vfs::from_packs(stacked(packs, &mods)) {
                Ok(mounted) => return Some(mounted),
                Err(error) => error,
            };
            let alone = |pack: &MountedPack| Vfs::from_packs(stacked(packs, slice::from_ref(pack)));
            let Some(culprit) = mods.iter().position(|pack| alone(pack).is_err()) else {
                // Mods that only fail together: leave them all out.
                for pack in mods {
                    self.skip(pack.root, error.to_string());
                }
                return None;
            };
            let pack = mods.remove(culprit);
            let reason = alone(&pack)
                .err()
                .map_or_else(|| error.to_string(), |e| e.to_string());
            self.skip(pack.root, reason);
        }
    }
}

fn stacked(packs: &[MountedPack], mods: &[MountedPack]) -> Vec<MountedPack> {
    packs.iter().chain(mods).cloned().collect()
}

#[cfg(test)]
mod tests;
