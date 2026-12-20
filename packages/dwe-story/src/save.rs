//! Saving edited story sections into a pack: one patch file a script
//! (`story/patches/<pack>_<nnn>.lua`, or the pack's own patch of that script when it has one) and
//! the edited dialogue lines in the pack's text tables, merged key by key as the game merges them.

use std::collections::BTreeMap;
use std::path::PathBuf;

use dwe_map::save::FileChange;
use dwe_pack::{AssetId, MountedPack, Vfs};

use crate::events::jumps_of;
use crate::file::{Section, StoryFile};
use crate::script::{LoadedScript, PATCH_FOLDER, StoryPatches};
use crate::texts::{ENGLISH, read_table_file, split_key, table_id, write_table};

/// What the editor shows when the code of a patch would not run.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum StoryProblem {
    Error(String),
    Warning(String),
}

impl StoryProblem {
    pub fn is_error(&self) -> bool {
        matches!(self, Self::Error(_))
    }
}

/// An edited script: the patch of the target pack as edited, and as it was when the editing
/// started (to merge with a file that changed since).
#[derive(Clone, Debug, PartialEq)]
pub struct ScriptDraft {
    pub file: StoryFile,
    pub base: StoryFile,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct StorySavePlan {
    pub changes: Vec<FileChange>,
    pub problems: Vec<StoryProblem>,
    /// The scripts whose map changes (`warp_to`) the save changes: `field/script_warps` must be
    /// made again.
    pub warps_changed: Vec<u16>,
}

impl StorySavePlan {
    pub fn has_errors(&self) -> bool {
        self.problems.iter().any(StoryProblem::is_error)
    }
}

/// The id of the patch a pack has for a script, if any (its first by id).
pub fn patch_of_pack(
    patches: &StoryPatches,
    pack: &str,
    script: u16,
) -> Option<(AssetId, PathBuf)> {
    patches
        .of_script(script)
        .find(|(source, _)| source.pack == pack)
        .map(|(source, _)| (source.id.clone(), source.file.clone()))
}

/// The name the editor gives a new patch of a script in a pack.
pub fn new_patch_id(pack: &str, script: u16) -> String {
    let pack: String = pack
        .chars()
        .map(|c| {
            if c.is_ascii_alphanumeric() {
                c.to_ascii_lowercase()
            } else {
                '_'
            }
        })
        .collect();
    format!("{PATCH_FOLDER}{pack}_{script:03}")
}

/// The header comment of a patch the editor writes.
pub fn patch_header(id: &str) -> String {
    format!("{id}.lua: written by dwe-mapper")
}

/// The patch of a script a pack starts editing from: its own, or an empty one.
pub fn starting_patch(patches: &StoryPatches, pack: &str, script: u16) -> StoryFile {
    patches
        .of_script(script)
        .find(|(source, _)| source.pack == pack)
        .map(|(_, file)| file.clone())
        .unwrap_or_else(|| StoryFile::new_patch(script, &patch_header(&new_patch_id(pack, script))))
}

/// Plans the files a save writes into `target`.
pub fn plan_story_save(
    vfs: &Vfs,
    patches: &StoryPatches,
    target: &MountedPack,
    scripts: &BTreeMap<u16, ScriptDraft>,
    texts: &BTreeMap<String, String>,
    language: &str,
) -> StorySavePlan {
    let mut plan = StorySavePlan::default();
    for (&script, draft) in scripts {
        if draft.file == draft.base {
            continue;
        }
        let (path, on_disk) = patch_of(patches, target, script);
        let file = saved_file(target, script, draft, on_disk);
        if let Err(error) = file.check_patch() {
            plan.problems
                .push(StoryProblem::Error(format!("script {script}: {error}")));
            continue;
        }
        let loaded = LoadedScript::load(vfs, patches, script);
        plan.problems
            .extend(sections_above(vfs, &loaded, &file, target, script));
        if warps_of(&loaded, &file, &draft.base) {
            plan.warps_changed.push(script);
        }
        plan.changes.push(FileChange {
            path,
            text: (!file.sections.is_empty()).then(|| file.write()),
        });
    }
    plan.changes.extend(text_changes(target, texts, language));
    plan
}

/// Where the target pack's patch of a script is, and the file there (None: a new patch).
fn patch_of(
    patches: &StoryPatches,
    target: &MountedPack,
    script: u16,
) -> (PathBuf, Option<StoryFile>) {
    let existing = patches
        .of_script(script)
        .find(|(source, _)| source.pack == target.id());
    match existing {
        Some((source, file)) => (source.file.clone(), Some(file.clone())),
        None => (
            target
                .root
                .join(format!("{}.lua", new_patch_id(target.id(), script))),
            None,
        ),
    }
}

/// The patch the save writes: the draft, merged into the file on disk when it changed there.
fn saved_file(
    target: &MountedPack,
    script: u16,
    draft: &ScriptDraft,
    on_disk: Option<StoryFile>,
) -> StoryFile {
    let new = on_disk.is_none();
    let mut file = match on_disk {
        // Nobody changed the file since the editing started: the draft is the file.
        Some(on_disk) if on_disk != draft.base => merge(on_disk, draft),
        _ => draft.file.clone(),
    };
    if new {
        // The draft may have started for another pack: the new file names itself.
        let id = new_patch_id(target.id(), script);
        file.preamble = StoryFile::new_patch(script, &patch_header(&id)).preamble;
    }
    file.drop_unreached_routines();
    if file.routines.is_empty() {
        file.has_routines = false;
    }
    file
}

/// A warning for each saved section a patch of a pack above the target wins over.
fn sections_above(
    vfs: &Vfs,
    loaded: &LoadedScript,
    file: &StoryFile,
    target: &MountedPack,
    script: u16,
) -> Vec<StoryProblem> {
    let above = |section: &Section| match loaded.origin(section.id) {
        Some(crate::script::SectionOrigin::Patch(index)) => {
            let (source, _) = &loaded.patches[index];
            (source.pack != target.id() && is_above(vfs, &source.pack, target.id()))
                .then(|| (section.id, source.name()))
        }
        _ => None,
    };
    file.sections
        .iter()
        .filter_map(above)
        .map(|(id, patch)| {
            StoryProblem::Warning(crate::language::say!(
                format!("script {script} section {id:#06x}: the patch {patch} is above and wins"),
                format!("script {script} sección {id:#06x}: el parche {patch} está encima y gana")
            ))
        })
        .collect()
}

/// Puts the draft's sections into a file that changed on disk since the editing started, and
/// drops the sections the draft dropped.
fn merge(mut on_disk: StoryFile, draft: &ScriptDraft) -> StoryFile {
    for section in &draft.file.sections {
        let _ = on_disk.take_section(&draft.file, section.id);
    }
    for section in &draft.base.sections {
        if draft.file.section(section.id).is_none() {
            on_disk.remove_section(section.id);
        }
    }
    on_disk
}

fn is_above(vfs: &Vfs, pack: &str, other: &str) -> bool {
    let position = |id: &str| vfs.packs().iter().position(|p| p.id() == id);
    matches!((position(pack), position(other)), (Some(a), Some(b)) if a > b)
}

/// Whether the map changes of the sections the save touches change.
fn warps_of(loaded: &LoadedScript, file: &StoryFile, base: &StoryFile) -> bool {
    let table = dwe_map::MapTable::default();
    let mut ids: Vec<u16> = file.sections.iter().map(|s| s.id).collect();
    ids.extend(base.sections.iter().map(|s| s.id));
    ids.sort_unstable();
    ids.dedup();
    ids.into_iter().any(|id| {
        let before = loaded
            .section(id)
            .map(|(_, from, block)| jumps_of(from, block, &table))
            .unwrap_or_default();
        let after = match file.section_block(id) {
            Some(block) => jumps_of(file, block, &table),
            None => loaded
                .module
                .as_ref()
                .and_then(|(_, module)| {
                    module
                        .section_block(id)
                        .map(|b| jumps_of(module, b, &table))
                })
                .unwrap_or_default(),
        };
        before != after
    })
}

/// The text tables of the target with the edited lines, merged into what it has.
fn text_changes(
    target: &MountedPack,
    texts: &BTreeMap<String, String>,
    language: &str,
) -> Vec<FileChange> {
    let language = if language.is_empty() {
        ENGLISH
    } else {
        language
    };
    let mut by_table: BTreeMap<&str, Vec<(&str, &str)>> = BTreeMap::new();
    for (key, text) in texts {
        if let Some((table, inner)) = split_key(key) {
            by_table.entry(table).or_default().push((inner, text));
        }
    }
    let mut changes = Vec::new();
    for (table, lines) in by_table {
        let id = table_id(language, table);
        let known = AssetId::parse(&id)
            .ok()
            .and_then(|id| target.file(&id).map(PathBuf::from));
        let path = known
            .clone()
            .unwrap_or_else(|| target.root.join(format!("{id}.yaml")));
        let mut merged = known
            .and_then(|file| read_table_file(&file).ok())
            .unwrap_or_default();
        for (key, text) in lines {
            merged.insert(key.to_owned(), text.to_owned());
        }
        changes.push(FileChange {
            path,
            text: Some(write_table(&merged)),
        });
    }
    changes
}

#[cfg(test)]
mod tests;
