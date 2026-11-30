//! Android: the flows that on desktop run on the game package's `dwx` and leave their result in `<data>/content`.
//! Here the launcher runs its own `dwx` (`libdwx.so` of its package) on a copy of the disc the player picked with the
//! system's file picker, cooks the result in a stage folder of its own and then moves it into the game's folders
//! (`files/content`, `files/packs`) with `DirectStorage`: the launcher and the engine are one app
//! (docs/architecture/android-launcher-bridge.md), so there is nothing to bridge. Progress and Stop are the launcher's.
//!
//! The pure parts (names, the copy loop, the packs' version rule, the storage and the game's lock file) are plain Rust
//! and run in the desktop tests; the flows that need the phone are `cfg(target_os = "android")`.

#![cfg_attr(not(target_os = "android"), allow(dead_code))]

use std::collections::BTreeMap;
use std::fs;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};

use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};

use crate::content::{self, InstallRecord};
use crate::disc;
use crate::failure::{code, Failure, Result};
use crate::manifest;

/// The key of the team's packs for Android in `game-manifest.json` (`packages`).
pub const PACKS_PLATFORM: &str = "android-aarch64";
/// The launcher's work folder for what it sends to the game (a `content/` folder in it is what is moved into the game's `files/content`).
pub const STAGE_FOLDER: &str = "stage";
/// The same temporary folder the desktop uses for a disc picked inside an archive.
pub const DISC_FOLDER: &str = "tmp";
/// The share of the install's bar that reading and cooking take; the transfer into the game takes the rest.
const WORK_SHARE: u64 = 85;

/// Which packs of the team the launcher last put into the game, and for which game build: a new game APK
/// brings its own packs and overwrites them (DweActivity.installPacks), so the record only counts for the same
/// game version.
#[derive(Debug, Clone, Default, Serialize, Deserialize, PartialEq, Eq)]
pub struct PacksApplied {
    pub game_version: String,
    pub packs_version: String,
}

/// Whether the packs of the release (`release_version`) should be sent: they are newer than what the installed game
/// build carries and than what the launcher already sent for that build, and the player did not just go back from
/// them (`previous` is the set kept by the last change; a rollback leaves the newer set there, so it is not offered
/// again until a still newer release comes).
pub fn packs_update_needed(release_version: &str, game_version: Option<&str>, applied: Option<&PacksApplied>, previous: Option<&PacksApplied>) -> bool {
    if !manifest::is_newer(release_version, game_version) {
        return false;
    }
    let game = game_version.unwrap_or_default();
    if previous.is_some_and(|kept| kept.game_version == game && kept.packs_version == release_version) {
        return false;
    }
    match (applied, game_version) {
        (Some(done), Some(game)) if done.game_version == game => manifest::is_newer(release_version, Some(&done.packs_version)),
        _ => true,
    }
}

/// The record of the packs that came with the game build itself (nothing was ever sent over them): the build's
/// version stands for the set.
pub fn packs_of_build(game_version: Option<&str>) -> PacksApplied {
    let game = game_version.unwrap_or_default().to_string();
    PacksApplied { game_version: game.clone(), packs_version: game }
}

/// The two records after new packs were sent: the applied one is the release; the kept one is what was applied before
/// (the packs of the game build itself when the launcher never sent any, or only for another build), or none when no
/// previous set is on disk (`kept`).
pub fn records_after_send(applied: Option<&PacksApplied>, game_version: Option<&str>, release: &str, kept: bool) -> (PacksApplied, Option<PacksApplied>) {
    let game = game_version.unwrap_or_default();
    let now = PacksApplied { game_version: game.to_string(), packs_version: release.to_string() };
    let before = applied.filter(|done| done.game_version == game).cloned().unwrap_or_else(|| packs_of_build(game_version));
    (now, kept.then_some(before))
}

/// A rollback swaps the set in place and the kept one, and their records with them.
pub fn swap_records(applied: &mut Option<PacksApplied>, previous: &mut Option<PacksApplied>) {
    std::mem::swap(applied, previous);
}

/// Whether going back to the previous packs is possible: a set is kept and it belongs to the installed game build
/// (a new game build overwrote the packs with its own, so an older set no longer fits it).
pub fn previous_packs_usable(kept: bool, record: Option<&PacksApplied>, game_version: Option<&str>) -> bool {
    kept && record.is_some_and(|r| r.game_version == game_version.unwrap_or_default())
}

/// The extension of a picked file's name, when it is something the launcher can read on a phone: a disc image (`.bin`,
/// `.iso`), its CUE sheet (picked together with the `.bin` files it names) or an archive holding one.
pub fn picked_extension(name: &str) -> Result<String> {
    let extension = Path::new(name).extension().map(|e| e.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
    match extension.as_str() {
        e if e == "cue" || e == "bin" || e == "iso" || disc::ARCHIVE_EXTENSIONS.contains(&e) => Ok(extension),
        "" => Err(Failure::new(code::UNSUPPORTED_FORMAT, "?")),
        _ => Err(Failure::new(code::UNSUPPORTED_FORMAT, extension)),
    }
}

/// Copies what the picker opened into the launcher's folder, honouring Stop; `progress(done, total)` in bytes (the
/// total is 0 when the source did not say). A stop or an error removes the half copy.
pub fn copy_picked(
    mut source: impl Read,
    total: u64,
    destination: &Path,
    cancel: &AtomicBool,
    progress: &mut dyn FnMut(u64, u64),
) -> Result<()> {
    if let Some(parent) = destination.parent() {
        fs::create_dir_all(parent)?;
    }
    let copied = (|| -> Result<()> {
        let mut out = fs::File::create(destination)?;
        let mut buffer = vec![0u8; 1 << 20];
        let mut done = 0u64;
        loop {
            if cancel.load(Ordering::SeqCst) {
                return Err(Failure::new(code::CANCELLED, ""));
            }
            let read = source.read(&mut buffer)?;
            if read == 0 {
                break;
            }
            out.write_all(&buffer[..read])?;
            done += read as u64;
            progress(done, total);
        }
        out.sync_all()?;
        Ok(())
    })();
    if copied.is_err() {
        let _ = fs::remove_file(destination);
    }
    copied
}

/// A percent of the whole install: `done` of `total` bytes of the step that spans `from..to`.
pub fn share(done: u64, total: u64, from: u64, to: u64) -> f64 {
    if total == 0 {
        return from as f64;
    }
    from as f64 + (done.min(total) as f64 * (to - from) as f64 / total as f64)
}


/// Where a write goes: `content` (the player's disc) or `packs` (the team's), both folders of the app's `files/`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Area {
    Content,
    Packs,
}

impl Area {
    pub fn name(self) -> &'static str {
        match self {
            Area::Content => "content",
            Area::Packs => "packs",
        }
    }
}

/// The files of a folder, relative with `/` and with their sizes; `install.yaml` last.
pub fn files_of(folder: &Path) -> Result<Vec<(String, u64)>> {
    fn walk(base: &Path, at: &Path, out: &mut Vec<(String, u64)>) -> Result<()> {
        let mut entries: Vec<_> = fs::read_dir(at)?.flatten().collect();
        entries.sort_by_key(|e| e.file_name());
        for entry in entries {
            let kind = entry.file_type()?;
            if kind.is_symlink() {
                continue;
            }
            if kind.is_dir() {
                walk(base, &entry.path(), out)?;
            } else if kind.is_file() {
                let relative = entry.path().strip_prefix(base).expect("under the base").to_string_lossy().replace('\\', "/");
                out.push((relative, entry.metadata()?.len()));
            }
        }
        Ok(())
    }
    let mut files = Vec::new();
    walk(folder, folder, &mut files)?;
    files.sort_by_key(|(name, _)| name == content::INSTALL_RECORD);
    Ok(files)
}

/// What is installed in the game's content folder.
#[derive(Debug, Clone, PartialEq)]
pub struct InstalledContent {
    pub has_base: bool,
    pub record: Option<InstallRecord>,
}

/// Where the finished content goes: the one place that knows how the game's folders are written. The pipeline (dwx,
/// cook, the picker, progress, Stop, updates) only talks to this trait; the launcher and the engine are one app, so
/// the implementation is `DirectStorage`.
pub trait ContentStorage {
    /// What is installed now; None when it cannot be asked.
    fn installed(&self) -> Option<InstalledContent>;
    /// Replaces the area's entries with the files of `folder`, atomically, verifying each file's SHA-256 before and
    /// after the move; the folder's entries are moved out of it.
    fn write(&self, area: Area, folder: &Path, cancel: &AtomicBool, progress: &mut dyn FnMut(u64, u64)) -> Result<()>;
    /// Removes the installed content.
    fn delete_content(&self) -> Result<()>;
    /// The version of the game build whose packs are in place (the packs a game build brings with it), if known.
    fn game_version(&self) -> Option<String>;
}

/// The lock file the game's activity keeps (`DweActivity.java`): its content is the pid of the game's process. It is
/// the real state of "the game is running": the file exists only between the activity's start and its end, and a pid
/// that is not the game's process any more (a game the system killed) does not count.
pub const GAME_LOCK: &str = "game.running";
/// The game's process is the app's package with this suffix (`android:process=":game"`).
const GAME_PROCESS_SUFFIX: &str = ":game";
/// The old provider's work folder, and the folder this storage retires replaced entries into.
const OLD_BRIDGE_FOLDER: &str = "bridge";
const RETIRED_FOLDER: &str = "retired";
/// The previous set of the team's packs (a whole copy of `packs`, kept when new packs are written), the folder it is
/// built in until the write is verified, and the one a rollback builds the packs to come in.
const PREVIOUS_PACKS: &str = "packs.previous";
const PREVIOUS_PACKS_NEW: &str = "packs.previous.new";
const PACKS_SWAP: &str = "packs.swap";
/// Where the old previous set waits while a rollback puts the set it rolled back from in its place.
const PREVIOUS_PACKS_OLD: &str = "packs.previous.old";
/// The journal inside the retired folder: one line per move, written and synced before the move is made, so a
/// process that dies half way leaves what is needed to put the old entries back (`recover`).
const JOURNAL_FILE: &str = ".journal";
/// The journal's last line once the new content is verified: from then on the retired entries are garbage.
const JOURNAL_COMMITTED: &str = "committed";
/// The journal's marker for "there was no entry before".
const JOURNAL_NONE: &str = "-";

/// Is the game running now (see `GAME_LOCK`).
pub fn game_running(files: &Path) -> bool {
    game_running_in(files, Path::new("/proc"))
}

fn game_running_in(files: &Path, proc_root: &Path) -> bool {
    let Ok(text) = fs::read_to_string(files.join(GAME_LOCK)) else { return false };
    let Ok(pid) = text.trim().parse::<u32>() else { return false };
    let Ok(cmdline) = fs::read(proc_root.join(pid.to_string()).join("cmdline")) else { return false };
    let name = cmdline.split(|b| *b == 0).next().unwrap_or_default();
    name == format!("{}{GAME_PROCESS_SUFFIX}", crate::android::GAME_PACKAGE).as_bytes()
}

/// The storage of the single app: the game's folders are the launcher's own `files/` folders, so it writes them
/// directly. The staged files are hashed, moved with one rename per entry (the stage is in the same `files/` folder),
/// and hashed again where they landed; the entry that was there goes to a retired folder first and comes back if
/// anything fails, so the game never finds half a pack. Nothing is written while the game runs.
pub struct DirectStorage {
    files: PathBuf,
    game_version: Option<String>,
}

impl DirectStorage {
    pub fn new(files: PathBuf, game_version: Option<String>) -> DirectStorage {
        DirectStorage { files, game_version }
    }

    fn area_folder(&self, area: Area) -> PathBuf {
        self.files.join(area.name())
    }

    fn retired_folder(&self) -> PathBuf {
        self.files.join(RETIRED_FOLDER)
    }

    /// Settles what an earlier interrupted write left, then opens a fresh retired folder with its journal. Fails
    /// (and writes nothing) while an old retired folder cannot be put back.
    fn begin_moves(&self) -> Result<Journal> {
        recover(&self.files)?;
        let retired = self.retired_folder();
        fs::create_dir_all(&retired)?;
        Journal::create(&retired.join(JOURNAL_FILE), &self.files, &retired)
    }

    fn previous_packs_folder(&self) -> PathBuf {
        self.files.join(PREVIOUS_PACKS)
    }

    /// Is a previous set of the team's packs kept.
    pub fn has_previous_packs(&self) -> bool {
        self.previous_packs_folder().is_dir()
    }

    /// Copies the packs in place into `packs.previous.new` (hard links, each file is only ever replaced by a rename,
    /// never written in place; a copy where links are refused). None when there are no packs to keep.
    fn snapshot_packs(&self) -> Result<Option<PathBuf>> {
        let packs = self.area_folder(Area::Packs);
        let new = self.files.join(PREVIOUS_PACKS_NEW);
        remove_tree(&new);
        if !packs.is_dir() || files_of(&packs)?.is_empty() {
            return Ok(None);
        }
        if let Err(failure) = link_tree(&packs, &new) {
            remove_tree(&new);
            return Err(failure);
        }
        Ok(Some(new))
    }

    /// The write was verified: the snapshot of the packs it replaced becomes the previous set, and the one before
    /// it goes. Without a snapshot (there were no packs) no stale set stays either. Best effort: the new packs are
    /// already in place, so a failure here only means there is nothing to go back to.
    fn keep_previous_packs(&self, snapshot: Option<PathBuf>) {
        let previous = self.previous_packs_folder();
        remove_tree(&previous);
        if let Some(snapshot) = snapshot {
            if let Err(failure) = rename(&snapshot, &previous) {
                crate::log_line!("the previous packs could not be kept: {failure}");
                remove_tree(&snapshot);
            }
        }
    }

    /// Goes back to the previous set of the team's packs; the set in place becomes the previous one, so going back
    /// can be undone (as the desktop rollback does). Same write-ahead journal as a write: the packs folder is moved
    /// to the retired folder first and the previous set comes in through a copy, so an interruption at any point is
    /// undone at the next start and the game never finds half a pack. `NO_PREVIOUS` when no set is kept.
    pub fn rollback_packs(&self) -> Result<()> {
        if game_running(&self.files) {
            return Err(Failure::new(code::GAME_RUNNING, ""));
        }
        recover(&self.files)?;
        let previous = self.previous_packs_folder();
        if !previous.is_dir() || files_of(&previous)?.is_empty() {
            return Err(Failure::new(code::NO_PREVIOUS, ""));
        }
        let swap = self.files.join(PACKS_SWAP);
        remove_tree(&swap);
        if let Err(failure) = link_tree(&previous, &swap) {
            remove_tree(&swap);
            return Err(failure);
        }
        let packs = self.area_folder(Area::Packs);
        let mut journal = match self.begin_moves() {
            Ok(journal) => journal,
            Err(failure) => {
                remove_tree(&swap);
                return Err(failure);
            }
        };
        let retired = self.retired_folder();
        let away = retired.join("0");
        let mut moved = Vec::new();
        let outcome = (|| -> Result<()> {
            if exists(&packs) {
                journal.record(Some(&away), &packs)?;
                rename(&packs, &away)?;
                moved.push((Some(away.clone()), packs.clone()));
            } else {
                journal.record(None, &packs)?;
                moved.push((None, packs.clone()));
            }
            rename(&swap, &packs)?;
            if files_of(&packs)? != files_of(&previous)? {
                return Err(Failure::new(code::IO, "the packs that came back differ from the kept set"));
            }
            Ok(())
        })();
        match outcome {
            Ok(()) => self.settle_rollback(journal.commit(), &moved, &away),
            Err(failure) => {
                remove_tree(&swap);
                if roll_back(&moved) {
                    remove_tree(&retired);
                    Err(failure)
                } else {
                    crate::log_line!("the rollback did not put everything back, the retired folder is kept: {failure}");
                    Err(Failure::new(code::IO, format!("rollback incomplete, old packs kept in {RETIRED_FOLDER}: {failure}")))
                }
            }
        }
    }

    /// The rollback's packs are in place and verified; `committed` is the journal's commit. When the commit failed the
    /// next start would put the newer packs back (the journal is not committed), so the move is undone now and the
    /// error returned: the disk and the answer agree. Otherwise the set rolled back from becomes the previous one,
    /// never leaving a moment without it: the old previous set is renamed aside first, the new one renamed in, and only
    /// then the old one deleted. A failure there is logged; the packs in place are right either way.
    fn settle_rollback(&self, committed: Result<()>, moved: &[Moved], away: &Path) -> Result<()> {
        let retired = self.retired_folder();
        if let Err(failure) = committed {
            if roll_back(moved) {
                remove_tree(&retired);
            } else {
                crate::log_line!("the rollback was not committed and could not be undone, the retired folder is kept: {failure}");
            }
            return Err(failure);
        }
        let previous = self.previous_packs_folder();
        if !exists(away) {
            // There was no set in place before the rollback: the old previous set stays rather than leaving none.
            remove_tree(&retired);
            return Ok(());
        }
        let aside = self.files.join(PREVIOUS_PACKS_OLD);
        remove_tree(&aside);
        let old_aside = if exists(&previous) {
            match rename(&previous, &aside) {
                Ok(()) => true,
                Err(failure) => {
                    crate::log_line!("the previous packs could not be moved aside, the set rolled back from is not kept: {failure}");
                    remove_tree(&retired);
                    return Ok(());
                }
            }
        } else {
            false
        };
        if let Err(failure) = rename(away, &previous) {
            crate::log_line!("the set rolled back from could not be kept as the previous one: {failure}");
            if old_aside {
                let _ = rename(&aside, &previous);
            }
        }
        remove_tree(&aside);
        remove_tree(&retired);
        Ok(())
    }

    /// Drops the previous set when it cannot be used with the installed game build (a new build overwrote the packs with
    /// its own, so an older set no longer fits it: `previous_packs_usable`). `record` is the settings' record of the
    /// previous set. Never touches a usable one. Call it after `tidy`, once the settings are loaded. True when it
    /// removed the set.
    pub fn drop_unusable_previous_packs(&self, record: Option<&PacksApplied>) -> bool {
        // An unknown build (the plugin did not answer) proves nothing: keep the set, a later start will know.
        if self.game_version.is_none() || !self.has_previous_packs() || previous_packs_usable(true, record, self.game_version.as_deref()) {
            return false;
        }
        crate::log_line!("the previous packs belong to another game build and are removed");
        remove_tree(&self.previous_packs_folder());
        true
    }

    /// Run at every start of the launcher. First puts back what an interrupted write or delete moved away (the
    /// retired folder is the only copy of the old content then: it is deleted only once the journal says the
    /// content is consistent, and kept if it cannot be restored). Then removes what the old two-app design left in
    /// `files/` (the provider's staging folder) and the orphan work folders of an install that died (`stage`, the
    /// disc copy in `tmp/disc`, half-built copies of the packs); never `content`, `packs`, `packs.previous` or `saves`.
    pub fn tidy(&self) {
        if let Err(failure) = recover(&self.files) {
            crate::log_line!("the interrupted write could not be undone, the retired folder is kept: {failure}");
        }
        remove_tree(&self.files.join(OLD_BRIDGE_FOLDER));
        remove_tree(&self.files.join(PREVIOUS_PACKS_NEW));
        remove_tree(&self.files.join(PREVIOUS_PACKS_OLD));
        remove_tree(&self.files.join(PACKS_SWAP));
        remove_tree(&self.files.join(STAGE_FOLDER));
        remove_tree(&self.files.join(DISC_FOLDER).join("disc"));
    }
}

impl ContentStorage for DirectStorage {
    fn installed(&self) -> Option<InstalledContent> {
        let content = self.area_folder(Area::Content);
        Some(InstalledContent { has_base: content::has_base_pack(&content), record: content::read_record(&content) })
    }

    fn write(&self, area: Area, folder: &Path, cancel: &AtomicBool, progress: &mut dyn FnMut(u64, u64)) -> Result<()> {
        if game_running(&self.files) {
            return Err(Failure::new(code::GAME_RUNNING, ""));
        }
        // What an interrupted write left is put back before anything else is touched.
        recover(&self.files)?;
        let files = files_of(folder)?;
        if files.is_empty() {
            return Err(Failure::new(code::IO, "nothing to write"));
        }
        // Both passes count: what is staged, then what landed.
        let total = 2 * files.iter().map(|(_, size)| size).sum::<u64>();
        let mut done = 0u64;
        let mut hashes = BTreeMap::new();
        for (relative, _) in &files {
            let hash = sha256_file(&folder.join(relative), cancel, &mut |n| {
                done += n;
                progress(done, total);
            })?;
            hashes.insert(relative.clone(), hash);
        }
        let target = self.area_folder(area);
        fs::create_dir_all(&target)?;
        // New packs: the set in place becomes the previous one (kept only if the write succeeds).
        let snapshot = if area == Area::Packs { self.snapshot_packs()? } else { None };
        let mut journal = match self.begin_moves() {
            Ok(journal) => journal,
            Err(failure) => {
                remove_tree(&self.files.join(PREVIOUS_PACKS_NEW));
                return Err(failure);
            }
        };
        let retired = self.retired_folder();
        let mut moved = Vec::new();
        let outcome = place(folder, &target, &retired, area, &mut moved, &mut journal).and_then(|()| {
            for (relative, hash) in &hashes {
                let landed = sha256_file(&target.join(relative), cancel, &mut |n| {
                    done += n;
                    progress(done, total);
                })?;
                if landed != *hash {
                    return Err(Failure::new(code::IO, format!("hash-mismatch: {relative}")));
                }
            }
            // Verified: from here on the retired entries are garbage. If the process dies before they are gone the
            // journal says so and the next start only deletes them; a failed commit is undone like any other failure.
            journal.commit()
        });
        match outcome {
            Ok(()) => {
                // After the commit, never before: a death in between would have the next start put the old packs back
                // while the previous set already was a copy of them.
                if area == Area::Packs {
                    self.keep_previous_packs(snapshot);
                }
                remove_tree(&retired);
                remove_tree(folder);
                Ok(())
            }
            Err(failure) => {
                remove_tree(&self.files.join(PREVIOUS_PACKS_NEW));
                // The old entries are the only copy: the retired folder goes only when all of them are back.
                if roll_back(&moved) {
                    remove_tree(&retired);
                    Err(failure)
                } else {
                    crate::log_line!("the rollback did not put everything back, the retired folder is kept: {failure}");
                    Err(Failure::new(code::IO, format!("rollback incomplete, old content kept in {RETIRED_FOLDER}: {failure}")))
                }
            }
        }
    }

    fn delete_content(&self) -> Result<()> {
        if game_running(&self.files) {
            return Err(Failure::new(code::GAME_RUNNING, ""));
        }
        let content = self.area_folder(Area::Content);
        if !exists(&content) {
            return Ok(());
        }
        let retired = self.retired_folder();
        let mut journal = self.begin_moves()?;
        let away = retired.join(Area::Content.name());
        journal.record(Some(&away), &content)?;
        rename(&content, &away)?;
        journal.commit()?;
        remove_tree(&retired);
        Ok(())
    }

    fn game_version(&self) -> Option<String> {
        self.game_version.clone()
    }
}

/// One moved entry: where the one it replaced went (if there was one), and the entry's place.
type Moved = (Option<PathBuf>, PathBuf);

fn exists(path: &Path) -> bool {
    fs::symlink_metadata(path).is_ok()
}

/// Copies a folder tree: each file is hard-linked (nothing is ever written into a file in place, only replaced by a
/// rename) and copied where the file system refuses links. Links and special files are skipped.
fn link_tree(from: &Path, to: &Path) -> Result<()> {
    fs::create_dir_all(to)?;
    for entry in fs::read_dir(from)?.flatten() {
        let kind = entry.file_type()?;
        let target = to.join(entry.file_name());
        if kind.is_dir() {
            link_tree(&entry.path(), &target)?;
        } else if kind.is_file() && fs::hard_link(entry.path(), &target).is_err() {
            fs::copy(entry.path(), &target)?;
        }
    }
    Ok(())
}

/// Deletes a file or folder; never follows a link into another folder.
fn remove_tree(path: &Path) {
    match fs::symlink_metadata(path) {
        Ok(meta) if meta.is_dir() => {
            let _ = fs::remove_dir_all(path);
        }
        Ok(_) => {
            let _ = fs::remove_file(path);
        }
        Err(_) => {}
    }
}

fn rename(from: &Path, to: &Path) -> Result<()> {
    fs::rename(from, to).map_err(|e| Failure::new(code::IO, format!("{} to {}: {e}", from.display(), to.display())))
}

/// Moves each top-level entry of the stage into the area, the replaced entry first to the retired folder. In
/// `content`, `install.yaml` goes last (a base pack is never described by a record that is not there yet) and the
/// other form of the base pack leaves (`base.pak` replaces a loose `base/` and the other way round). Fills `moved`
/// as it goes so the caller can roll back.
fn place(stage: &Path, target: &Path, retired: &Path, area: Area, moved: &mut Vec<Moved>, journal: &mut Journal) -> Result<()> {
    let mut names: Vec<String> = fs::read_dir(stage)?.flatten().map(|e| e.file_name().to_string_lossy().into_owned()).collect();
    names.sort();
    if area == Area::Content {
        if let Some(at) = names.iter().position(|n| n == content::INSTALL_RECORD) {
            let record = names.remove(at);
            names.push(record);
        }
    }
    for name in names {
        let entry = target.join(&name);
        let away = if exists(&entry) {
            let away = retired.join(moved.len().to_string());
            journal.record(Some(&away), &entry)?;
            rename(&entry, &away)?;
            Some(away)
        } else {
            // Nothing there yet: if the process dies now, undoing means removing what landed.
            journal.record(None, &entry)?;
            None
        };
        moved.push((away, entry.clone()));
        rename(&stage.join(&name), &entry)?;
        if area == Area::Content && (name == content::BASE_ARCHIVE || name == content::BASE_PACK) {
            let other = target.join(if name == content::BASE_ARCHIVE { content::BASE_PACK } else { content::BASE_ARCHIVE });
            if exists(&other) {
                let gone = retired.join(format!("other{}", moved.len()));
                journal.record(Some(&gone), &other)?;
                rename(&other, &gone)?;
                moved.push((Some(gone), other));
            }
        }
    }
    Ok(())
}

/// Puts back what was moved away, newest first; true when every entry is back. An entry whose retired copy is not
/// there was never moved (the process died between the journal line and the rename): it is still the old one and
/// stays untouched.
fn roll_back(moved: &[Moved]) -> bool {
    let mut all_back = true;
    for (away, entry) in moved.iter().rev() {
        match away {
            Some(away) if !exists(away) => {}
            Some(away) => {
                remove_tree(entry);
                if fs::rename(away, entry).is_err() {
                    all_back = false;
                }
            }
            None => remove_tree(entry),
        }
    }
    all_back
}

/// The write-ahead journal of the moves of one write: `<retired>/.journal`. Lines are `<retired entry or "-">`, a tab
/// and the entry's place, both relative (to the retired folder and to `files/`); the last line may be `committed`.
struct Journal {
    file: fs::File,
    files: PathBuf,
    retired: PathBuf,
}

impl Journal {
    fn create(path: &Path, files: &Path, retired: &Path) -> Result<Journal> {
        let file = fs::File::create(path)?;
        file.sync_all()?;
        Ok(Journal { file, files: files.to_path_buf(), retired: retired.to_path_buf() })
    }

    /// Writes and syncs the line of a move that is about to be made.
    fn record(&mut self, away: Option<&Path>, entry: &Path) -> Result<()> {
        let relative = |path: &Path, base: &Path| path.strip_prefix(base).map(|p| p.to_string_lossy().replace('\\', "/")).ok();
        let away = match away {
            Some(away) => relative(away, &self.retired),
            None => Some(JOURNAL_NONE.to_string()),
        };
        let (Some(away), Some(entry)) = (away, relative(entry, &self.files)) else {
            return Err(Failure::new(code::IO, "a move outside the game's folders"));
        };
        if [&away, &entry].iter().any(|text| text.contains(['\t', '\n'])) {
            return Err(Failure::new(code::IO, format!("a name the journal cannot hold: {entry}")));
        }
        self.file.write_all(format!("{away}\t{entry}\n").as_bytes())?;
        self.file.sync_all()?;
        Ok(())
    }

    /// The new content is verified: what was retired is garbage now.
    fn commit(&mut self) -> Result<()> {
        self.file.write_all(format!("{JOURNAL_COMMITTED}\n").as_bytes())?;
        self.file.sync_all()?;
        Ok(())
    }
}

/// Settles the retired folder an interrupted write or delete left in `files/`: with a committed journal (or none: the
/// process died before moving anything) it is garbage and goes; otherwise every journaled move is undone, and the
/// folder goes only when all the old entries are back. Fails, keeping the folder, when one cannot be put back.
fn recover(files: &Path) -> Result<()> {
    let retired = files.join(RETIRED_FOLDER);
    if !exists(&retired) {
        return Ok(());
    }
    let text = fs::read_to_string(retired.join(JOURNAL_FILE)).unwrap_or_default();
    // A line without its newline was cut off while it was written: its move was not made.
    let complete = text.rfind('\n').map_or("", |end| &text[..=end]);
    if !complete.lines().any(|line| line == JOURNAL_COMMITTED) {
        let moved: Vec<Moved> = complete
            .lines()
            .filter_map(|line| line.split_once('\t'))
            .map(|(away, entry)| ((away != JOURNAL_NONE).then(|| retired.join(away)), files.join(entry)))
            .collect();
        if !roll_back(&moved) {
            return Err(Failure::new(code::IO, "the old content could not be put back"));
        }
    }
    remove_tree(&retired);
    Ok(())
}

/// The SHA-256 of a file in lowercase hex, honouring Stop; `bytes` hears every chunk read.
fn sha256_file(path: &Path, cancel: &AtomicBool, bytes: &mut dyn FnMut(u64)) -> Result<String> {
    let mut input = fs::File::open(path)?;
    let mut hash = Sha256::new();
    let mut buffer = vec![0u8; 1 << 20];
    loop {
        if cancel.load(Ordering::SeqCst) {
            return Err(Failure::new(code::CANCELLED, ""));
        }
        let read = input.read(&mut buffer)?;
        if read == 0 {
            break;
        }
        hash.update(&buffer[..read]);
        bytes(read as u64);
    }
    Ok(hash.finalize().iter().map(|b| format!("{b:02x}")).collect())
}

/// The app's `files/` folder: the game's and the launcher's data live in it.
#[cfg(target_os = "android")]
pub fn files_folder() -> PathBuf {
    crate::android::files_dir().unwrap_or_else(crate::settings::default_data_folder)
}

/// The storage this build uses.
#[cfg(target_os = "android")]
pub fn storage(app: &tauri::AppHandle) -> DirectStorage {
    DirectStorage::new(files_folder(), crate::android::game_app(app).version_name)
}

/// What the game's content says about itself; None on any system where the game is not part of this app.
pub fn installed_content(app: &tauri::AppHandle) -> Option<InstalledContent> {
    #[cfg(target_os = "android")]
    {
        storage(app).installed()
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        None
    }
}

/// Keeps `AppState::game_running` true while the game's process lives (`game_running`) and tells the page
/// (`game-exited`) when it ends, so the launcher can show it again as it was left. Runs for the life of the app.
#[cfg(target_os = "android")]
pub fn watch_game(app: tauri::AppHandle) {
    use tauri::Manager;
    std::thread::spawn(move || {
        let files = files_folder();
        loop {
            std::thread::sleep(std::time::Duration::from_millis(700));
            let running = game_running(&files);
            let was = app.state::<crate::AppState>().game_running.swap(running, Ordering::SeqCst);
            if was != running {
                crate::log_line!("the game {}", if running { "is running" } else { "ended" });
                if !running {
                    crate::commands::emit_game_exited(&app);
                }
            }
        }
    });
}

/// Reads the player's disc (what the picker returned) and puts the result into the game: copy, identify, extract and
/// cook in the launcher's folder, move it into the game's folders (DirectStorage). Blocking; the page's Stop is `cancel`. On any error or
/// a stop the game's content stays as it was and the launcher's work folders are removed.
#[cfg(target_os = "android")]
pub fn install_picked(app: &tauri::AppHandle, data: &Path, cancel: &AtomicBool, uris: &[String]) -> Result<()> {
    use crate::content::Identity;
    use crate::failure::code::{NOT_THE_GAME, OTHER_REGION};

    let emit = |task: &'static str, percent: Option<f64>, step: Option<&str>, done: u64, total: u64| {
        crate::commands::emit(app, task, percent, step.map(str::to_string), done, total);
    };
    let environment = crate::android::environment(app)?;
    let dwx = crate::android::dwx_path()?;
    let tmp = data.join(DISC_FOLDER).join("disc");
    let stage = data.join(STAGE_FOLDER);
    let clean = || {
        let _ = fs::remove_dir_all(&tmp);
        let _ = fs::remove_dir_all(&stage);
    };
    clean();
    let work = || -> Result<()> {
        emit("unpack", Some(0.0), None, 0, 0);
        // Several files may be picked at once: a CUE sheet names its BIN files by name, so each is copied under its own.
        let mut pickeds = Vec::new();
        for uri in uris {
            let picked = crate::android::open_picked(app, uri)?;
            picked_extension(&picked.name)?;
            pickeds.push(picked);
        }
        let all: u64 = pickeds.iter().map(|picked| picked.size.unwrap_or(0)).sum();
        let (mut before, mut chosen) = (0u64, None::<PathBuf>);
        for picked in pickeds {
            let name = Path::new(&picked.name).file_name().map_or_else(|| "disc.bin".to_string(), |n| n.to_string_lossy().into_owned());
            let copy = tmp.join(&name);
            crate::log_line!("copying the picked file ({name}, {:?} bytes) into the launcher's folder", picked.size);
            let size = picked.size.unwrap_or(0);
            copy_picked(picked.file, size, &copy, cancel, &mut |done, _| {
                emit("unpack", (all > 0).then(|| share(before + done, all, 0, 100)), None, before + done, all);
            })?;
            before += size;
            let cue = copy.extension().is_some_and(|e| e.eq_ignore_ascii_case("cue"));
            if chosen.is_none() || cue {
                chosen = Some(copy);
            }
        }
        let chosen = chosen.ok_or_else(|| Failure::new(code::CANCELLED, ""))?;
        let image = disc::unpack(&disc::classify(&chosen)?, &tmp.join("unpacked"))?;
        if let Some(missing) = disc::missing_cue_files(&image).into_iter().next() {
            return Err(Failure::new(code::MISSING_FILE, missing));
        }
        emit("identify", None, None, 0, 0);
        match content::identify(&dwx, &image, cancel)? {
            Identity::Supported(version) => crate::log_line!("the disc is the supported release ({version})"),
            Identity::OtherVersion(version) => return Err(Failure::new(OTHER_REGION, version)),
            Identity::Unknown => return Err(Failure::new(NOT_THE_GAME, "")),
        }
        emit("extract", Some(0.0), Some("read"), 0, 0);
        content::extract(&dwx, &image, Path::new(uris.first().map_or("", String::as_str)), environment.extractor_version, &stage, cancel, |p| {
            emit("extract", Some(share(u64::from(p.percent), 100, 0, WORK_SHARE)), Some(&p.step), 0, 0);
        })?;
        // The disc copy is not needed any more: free it before the result is copied into the game.
        let _ = fs::remove_dir_all(&tmp);
        let result = content::content_folder(&stage);
        storage(app).write(Area::Content, &result, cancel, &mut |done, total| {
            emit("extract", Some(share(done, total, WORK_SHARE, 100)), Some("transfer"), done, total);
        })
    };
    let outcome = work();
    clean();
    match &outcome {
        Ok(()) => crate::log_line!("the disc is installed in the game's content"),
        Err(failure) => crate::log_line!("the disc was not installed: {failure}"),
    }
    outcome
}

/// Sends a folder of the team's packs (unpacked from the verified package) to the game's `packs` area.
#[cfg(target_os = "android")]
pub fn send_packs(app: &tauri::AppHandle, folder: &Path, cancel: &AtomicBool) -> Result<()> {
    storage(app).write(Area::Packs, folder, cancel, &mut |done, total| {
        crate::commands::emit(app, "install", Some(share(done, total, 0, 100)), None, done, total);
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Cursor;

    #[test]
    fn only_what_a_phone_can_read_is_accepted() {
        assert_eq!(picked_extension("Digimon World (USA).BIN").unwrap(), "bin");
        assert_eq!(picked_extension("disc.iso").unwrap(), "iso");
        assert_eq!(picked_extension("disc.zip").unwrap(), "zip");
        assert_eq!(picked_extension("disc.7z").unwrap(), "7z");
        // A cue sheet comes with the bin files it names (picked together).
        assert_eq!(picked_extension("disc.cue").unwrap(), "cue");
        assert_eq!(picked_extension("disc.chd").unwrap_err(), Failure::new(code::UNSUPPORTED_FORMAT, "chd"));
        assert_eq!(picked_extension("disc").unwrap_err(), Failure::new(code::UNSUPPORTED_FORMAT, "?"));
    }

    #[test]
    fn the_team_packs_go_only_when_newer_and_not_sent_twice() {
        let applied = |game: &str, packs: &str| Some(PacksApplied { game_version: game.into(), packs_version: packs.into() });
        // Older or equal to what the game build carries: nothing to send.
        assert!(!packs_update_needed("0.1.0-beta.10", Some("0.1.0-beta.10"), None, None));
        assert!(!packs_update_needed("0.1.0-beta.9", Some("0.1.0-beta.10"), None, None));
        // Newer: send, unless the launcher already sent that (or a newer one) for this build.
        assert!(packs_update_needed("0.1.0-beta.11", Some("0.1.0-beta.10"), None, None));
        assert!(!packs_update_needed("0.1.0-beta.11", Some("0.1.0-beta.10"), applied("0.1.0-beta.10", "0.1.0-beta.11").as_ref(), None));
        assert!(packs_update_needed("0.1.0-beta.12", Some("0.1.0-beta.10"), applied("0.1.0-beta.10", "0.1.0-beta.11").as_ref(), None));
        // A new game build overwrote the packs: the old record does not count.
        assert!(packs_update_needed("0.1.0-beta.12", Some("0.1.0-beta.11"), applied("0.1.0-beta.10", "0.1.0-beta.12").as_ref(), None));
        // No game version known: whatever is published is new.
        assert!(packs_update_needed("0.1.0-beta.1", None, None, None));
        // The player went back from beta.11 (it is the kept set now): it is not offered again, a newer one is.
        let back = applied("0.1.0-beta.10", "0.1.0-beta.10");
        let kept = applied("0.1.0-beta.10", "0.1.0-beta.11");
        assert!(!packs_update_needed("0.1.0-beta.11", Some("0.1.0-beta.10"), back.as_ref(), kept.as_ref()));
        assert!(packs_update_needed("0.1.0-beta.12", Some("0.1.0-beta.10"), back.as_ref(), kept.as_ref()));
        // A kept set of another game build says nothing about this one.
        let other = applied("0.1.0-beta.9", "0.1.0-beta.11");
        assert!(packs_update_needed("0.1.0-beta.11", Some("0.1.0-beta.10"), back.as_ref(), other.as_ref()));
    }

    #[test]
    fn the_copy_reports_its_bytes_and_a_stop_leaves_nothing() {
        let dir = tempfile::tempdir().unwrap();
        let target = dir.path().join("tmp/disc/picked.bin");
        let bytes = vec![7u8; (3 << 20) + 5];
        let mut seen = Vec::new();
        copy_picked(Cursor::new(bytes.clone()), bytes.len() as u64, &target, &AtomicBool::new(false), &mut |d, t| seen.push((d, t))).unwrap();
        assert_eq!(fs::read(&target).unwrap(), bytes);
        assert_eq!(seen.last(), Some(&(bytes.len() as u64, bytes.len() as u64)));
        assert!(seen.windows(2).all(|w| w[0].0 < w[1].0));

        let stopped = dir.path().join("tmp/disc/stopped.bin");
        let failure = copy_picked(Cursor::new(bytes), 0, &stopped, &AtomicBool::new(true), &mut |_, _| {}).unwrap_err();
        assert_eq!(failure.code, code::CANCELLED);
        assert!(!stopped.exists());
    }

    #[test]
    fn the_bar_is_split_between_work_and_transfer() {
        assert_eq!(share(0, 100, 0, 85), 0.0);
        assert_eq!(share(100, 100, 0, 85), 85.0);
        assert_eq!(share(50, 100, 85, 100), 92.5);
        assert_eq!(share(5, 0, 10, 20), 10.0);
        assert_eq!(share(300, 100, 0, 100), 100.0);
    }


    fn write_file(path: &Path, bytes: &[u8]) {
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, bytes).unwrap();
    }

    /// A stage folder with a content as the launcher cooks it: base.pak, a folder and the record.
    fn staged(root: &Path, base: &[u8]) -> PathBuf {
        let stage = root.join("stage").join("content");
        write_file(&stage.join("base.pak"), base);
        write_file(&stage.join("ui_original/menu.png"), b"menu");
        write_file(&stage.join("install.yaml"), b"extractor_version: 16\ndisc_image: \"content://a\"\n");
        stage
    }

    #[test]
    fn written_content_replaces_the_installed_one_and_leaves_the_rest() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("saves/slot1.sav"), b"save");
        write_file(&files.join("content/base.pak"), b"old");
        write_file(&files.join("content/ui_original/old.png"), b"old");
        write_file(&files.join("content/extra.txt"), b"other");
        let storage = DirectStorage::new(files.clone(), Some("0.1.8".into()));
        let stage = staged(dir.path(), b"new base");
        let mut seen = Vec::new();
        storage.write(Area::Content, &stage, &AtomicBool::new(false), &mut |d, t| seen.push((d, t))).unwrap();
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"new base");
        assert!(files.join("content/ui_original/menu.png").is_file());
        assert!(!files.join("content/ui_original/old.png").exists(), "an entry is replaced whole");
        assert!(files.join("content/extra.txt").is_file(), "what is not written stays");
        assert_eq!(fs::read(files.join("saves/slot1.sav")).unwrap(), b"save");
        assert!(!stage.exists() && !files.join("retired").exists(), "nothing of the work is left");
        // Both passes are counted and the bar ends full.
        assert_eq!(seen.last().map(|(d, t)| d == t), Some(true));
        let installed = storage.installed().unwrap();
        assert!(installed.has_base);
        assert_eq!(installed.record.unwrap().extractor_version, 16);
        assert_eq!(storage.game_version().as_deref(), Some("0.1.8"));
    }

    #[test]
    fn a_loose_base_gives_way_to_the_archive() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("content/base/pack.yaml"), b"loose");
        let storage = DirectStorage::new(files.clone(), None);
        storage.write(Area::Content, &staged(dir.path(), b"archive"), &AtomicBool::new(false), &mut |_, _| {}).unwrap();
        assert!(files.join("content/base.pak").is_file());
        assert!(!files.join("content/base").exists());
    }

    #[test]
    fn a_stop_or_a_failure_leaves_the_content_as_it_was() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("content/base.pak"), b"old");
        let storage = DirectStorage::new(files.clone(), None);
        let stage = staged(dir.path(), b"new");
        let stopped = storage.write(Area::Content, &stage, &AtomicBool::new(true), &mut |_, _| {}).unwrap_err();
        assert_eq!(stopped.code, code::CANCELLED);
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"old");
        assert!(stage.join("base.pak").is_file(), "a stopped write keeps its stage");
    }

    #[test]
    fn a_move_that_fails_half_way_puts_everything_back() {
        let dir = tempfile::tempdir().unwrap();
        let target = dir.path().join("files/packs");
        write_file(&target.join("b.pak"), b"old b");
        let stage = dir.path().join("stage/packs");
        write_file(&stage.join("a.pak"), b"new a");
        write_file(&stage.join("b.pak"), b"new b");
        // a.pak lands; b.pak must retire the old one first and its retired folder is not there: the move fails.
        let mut moved = Vec::new();
        let mut journal = Journal::create(&dir.path().join("journal"), dir.path(), &dir.path().join("no-such-folder")).unwrap();
        let outcome = place(&stage, &target, &dir.path().join("no-such-folder"), Area::Packs, &mut moved, &mut journal);
        assert!(outcome.is_err());
        assert!(target.join("a.pak").is_file());
        assert!(roll_back(&moved));
        assert!(!target.join("a.pak").exists(), "what landed goes");
        assert_eq!(fs::read(target.join("b.pak")).unwrap(), b"old b");
    }

    #[test]
    fn nothing_is_written_while_the_game_runs() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        let proc = dir.path().join("proc");
        write_file(&files.join("content/base.pak"), b"old");
        write_file(&files.join(GAME_LOCK), b"4242\n");
        // No such process: a lock left by a game that died does not count.
        assert!(!game_running_in(&files, &proc));
        // The pid belongs to another program: neither.
        write_file(&proc.join("4242/cmdline"), b"com.other.app\0");
        assert!(!game_running_in(&files, &proc));
        write_file(&proc.join("4242/cmdline"), b"org.indiemoddinggames.dwe:game\0");
        assert!(game_running_in(&files, &proc));
        // A pid that is not a number is no lock.
        write_file(&files.join(GAME_LOCK), b"nope");
        assert!(!game_running_in(&files, &proc));
    }

    #[test]
    fn the_real_lock_blocks_writes_and_deletes() {
        // Only the lock's own pid check matters here: on this machine no process has the game's name, so a lock never
        // blocks, which is what `nothing_is_written_while_the_game_runs` proves with a fake proc folder.
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("content/base.pak"), b"old");
        write_file(&files.join(GAME_LOCK), b"1");
        let storage = DirectStorage::new(files.clone(), None);
        assert!(!game_running(&files));
        storage.delete_content().unwrap();
        assert!(!files.join("content").exists());
        assert!(!files.join("retired").exists());
        // No content: nothing to delete is not an error.
        storage.delete_content().unwrap();
    }

    #[test]
    fn what_the_old_provider_left_goes_and_the_players_data_stays() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("bridge/tx/abc/file"), b"x");
        write_file(&files.join("retired/0"), b"x");
        write_file(&files.join("stage/content/base.pak"), b"half");
        write_file(&files.join("saves/slot1.sav"), b"save");
        write_file(&files.join("content/base.pak"), b"base");
        write_file(&files.join("packs/game.pak"), b"pack");
        DirectStorage::new(files.clone(), None).tidy();
        assert!(!files.join("bridge").exists() && !files.join("retired").exists() && !files.join("stage").exists());
        for kept in ["saves/slot1.sav", "content/base.pak", "packs/game.pak"] {
            assert!(files.join(kept).is_file(), "{kept}");
        }
    }

    /// A write the process died in: the old `base.pak` and `ui_original` are in retired/, new ones are in content/,
    /// install.yaml is still the old one; the journal has the moves.
    fn interrupted_write(files: &Path, journal: &str) {
        write_file(&files.join("content/base.pak"), b"new base");
        write_file(&files.join("content/ui_original/menu.png"), b"new menu");
        write_file(&files.join("content/install.yaml"), b"old record");
        write_file(&files.join("retired/0"), b"old base");
        write_file(&files.join("retired/1/menu.png"), b"old menu");
        write_file(&files.join("retired/.journal"), journal.as_bytes());
    }

    #[test]
    fn an_interrupted_write_is_undone_at_the_next_start() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("saves/slot1.sav"), b"save");
        write_file(&files.join("stage/content/base.pak"), b"half");
        interrupted_write(&files, "0\tcontent/base.pak\n1\tcontent/ui_original\n-\tcontent/extra.txt\n");
        let storage = DirectStorage::new(files.clone(), None);
        storage.tidy();
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"old base");
        assert_eq!(fs::read(files.join("content/ui_original/menu.png")).unwrap(), b"old menu");
        assert_eq!(fs::read(files.join("content/install.yaml")).unwrap(), b"old record");
        assert!(!files.join("content/extra.txt").exists());
        assert!(!files.join("retired").exists() && !files.join("stage").exists(), "the work folders go once consistent");
        assert_eq!(fs::read(files.join("saves/slot1.sav")).unwrap(), b"save");
    }

    #[test]
    fn a_move_cut_off_before_its_rename_leaves_the_old_entry_alone() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("content/base.pak"), b"old base");
        // The journal line was written, the process died before the rename: retired/0 does not exist. The last line
        // has no newline (cut off while written) and is ignored.
        write_file(&files.join("retired/.journal"), b"0\tcontent/base.pak\n1\tcontent/ui_ori");
        DirectStorage::new(files.clone(), None).tidy();
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"old base");
        assert!(!files.join("retired").exists());
    }

    #[test]
    fn a_committed_journal_only_deletes_the_retired_entries() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        interrupted_write(&files, "0\tcontent/base.pak\n1\tcontent/ui_original\ncommitted\n");
        DirectStorage::new(files.clone(), None).tidy();
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"new base");
        assert!(!files.join("retired").exists());
    }

    #[test]
    fn a_write_after_an_interrupted_one_recovers_first() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        interrupted_write(&files, "0\tcontent/base.pak\n1\tcontent/ui_original\n");
        let storage = DirectStorage::new(files.clone(), None);
        // Stopped at once: the write must not have destroyed the only backup on its way in.
        let stopped = storage.write(Area::Content, &staged(dir.path(), b"newer"), &AtomicBool::new(true), &mut |_, _| {}).unwrap_err();
        assert_eq!(stopped.code, code::CANCELLED);
        assert_eq!(fs::read(files.join("content/base.pak")).unwrap(), b"old base");
        assert_eq!(fs::read(files.join("content/ui_original/menu.png")).unwrap(), b"old menu");
    }

    #[test]
    fn a_rollback_that_fails_keeps_the_retired_folder() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        // The old entry cannot be put back: the place's parent is a file.
        write_file(&files.join("content"), b"a file where the folder should be");
        write_file(&files.join("retired/0/deep.png"), b"old");
        write_file(&files.join("retired/.journal"), b"0\tcontent/sub/deep\n");
        assert!(!roll_back(&[(Some(files.join("retired/0")), files.join("content/sub/deep"))]));
        assert!(recover(&files).is_err());
        assert!(files.join("retired/0/deep.png").is_file(), "the only copy stays");
        // And tidy neither deletes it nor fails.
        DirectStorage::new(files.clone(), None).tidy();
        assert!(files.join("retired/0/deep.png").is_file());
        // A write refuses to start over it.
        let failure = DirectStorage::new(files.clone(), None).begin_moves().err().unwrap();
        assert_eq!(failure.code, code::IO);
        assert!(files.join("retired/0/deep.png").is_file());
    }

    /// A stage folder of the team's packs as the launcher unpacks them.
    fn staged_packs(root: &Path, files: &[(&str, &str)]) -> PathBuf {
        let stage = root.join("stage").join("packs");
        for (name, text) in files {
            write_file(&stage.join(name), text.as_bytes());
        }
        stage
    }

    fn send(storage: &DirectStorage, root: &Path, files: &[(&str, &str)]) {
        storage.write(Area::Packs, &staged_packs(root, files), &AtomicBool::new(false), &mut |_, _| {}).unwrap();
    }

    fn read(files: &Path, relative: &str) -> String {
        fs::read_to_string(files.join(relative)).unwrap()
    }

    #[test]
    fn new_packs_keep_the_set_they_replace_and_only_one() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs/game.pak"), b"apk game");
        write_file(&files.join("packs/.installed"), b"stamp");
        write_file(&files.join("content/base.pak"), b"disc");
        let storage = DirectStorage::new(files.clone(), Some("0.1.8".into()));
        assert!(!storage.has_previous_packs());
        send(&storage, dir.path(), &[("game.pak", "v1"), ("extra.pak", "e1")]);
        assert!(storage.has_previous_packs());
        assert_eq!(read(&files, "packs/game.pak"), "v1");
        assert_eq!(read(&files, "packs.previous/game.pak"), "apk game");
        assert_eq!(read(&files, "packs.previous/.installed"), "stamp", "the whole set, marker included");
        assert!(!files.join("packs.previous/extra.pak").exists());
        // A second update: the one before the previous goes, only current and previous stay.
        send(&storage, dir.path(), &[("game.pak", "v2")]);
        assert_eq!(read(&files, "packs/game.pak"), "v2");
        assert_eq!(read(&files, "packs.previous/game.pak"), "v1");
        assert_eq!(read(&files, "packs.previous/extra.pak"), "e1");
        // The player's content is not part of it, and no work folder is left.
        assert_eq!(read(&files, "content/base.pak"), "disc");
        assert!(!files.join("retired").exists() && !files.join("packs.previous.new").exists() && !files.join("packs.swap").exists());
        assert!(!files.join("content.previous").exists());
    }

    #[test]
    fn a_failed_or_stopped_write_of_packs_keeps_the_old_previous_set() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs/game.pak"), b"v2");
        write_file(&files.join("packs.previous/game.pak"), b"v1");
        let storage = DirectStorage::new(files.clone(), None);
        let stopped = storage.write(Area::Packs, &staged_packs(dir.path(), &[("game.pak", "v3")]), &AtomicBool::new(true), &mut |_, _| {}).unwrap_err();
        assert_eq!(stopped.code, code::CANCELLED);
        assert_eq!(read(&files, "packs/game.pak"), "v2");
        assert_eq!(read(&files, "packs.previous/game.pak"), "v1");
        assert!(!files.join("packs.previous.new").exists());
    }

    #[test]
    fn the_first_packs_without_any_before_leave_no_previous_set() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs.previous/old.pak"), b"stale");
        let storage = DirectStorage::new(files.clone(), None);
        send(&storage, dir.path(), &[("game.pak", "v1")]);
        assert!(!storage.has_previous_packs(), "a stale set is not left behind");
        assert_eq!(storage.rollback_packs().unwrap_err().code, code::NO_PREVIOUS);
    }

    #[test]
    fn a_rollback_swaps_the_two_sets_and_can_be_undone() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs/game.pak"), b"apk game");
        write_file(&files.join("saves/slot1.sav"), b"save");
        write_file(&files.join("content/base.pak"), b"disc");
        let storage = DirectStorage::new(files.clone(), None);
        send(&storage, dir.path(), &[("game.pak", "v1"), ("extra.pak", "e1")]);
        storage.rollback_packs().unwrap();
        // The set before is exactly back (the pack the newer one added is gone) and the newer one is the previous.
        assert_eq!(read(&files, "packs/game.pak"), "apk game");
        assert!(!files.join("packs/extra.pak").exists());
        assert_eq!(read(&files, "packs.previous/game.pak"), "v1");
        assert_eq!(read(&files, "packs.previous/extra.pak"), "e1");
        assert!(!files.join("retired").exists() && !files.join("packs.swap").exists());
        assert_eq!(read(&files, "saves/slot1.sav"), "save");
        assert_eq!(read(&files, "content/base.pak"), "disc");
        // Going back again goes forward.
        storage.rollback_packs().unwrap();
        assert_eq!(read(&files, "packs/game.pak"), "v1");
        assert_eq!(read(&files, "packs/extra.pak"), "e1");
        assert_eq!(read(&files, "packs.previous/game.pak"), "apk game");
    }

    /// The disk as a rollback leaves it right before its commit: the newer packs went to retired/0, the kept set is in place.
    fn rollback_before_commit(files: &Path) -> Vec<Moved> {
        write_file(&files.join("packs/game.pak"), b"v0");
        write_file(&files.join("packs.previous/game.pak"), b"v0");
        write_file(&files.join("retired/0/game.pak"), b"v1");
        write_file(&files.join("retired/.journal"), b"0\tpacks\n");
        vec![(Some(files.join("retired/0")), files.join("packs"))]
    }

    #[test]
    fn a_rollback_whose_commit_failed_is_undone_in_process_and_reports_the_error() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        let moved = rollback_before_commit(&files);
        let storage = DirectStorage::new(files.clone(), None);
        let failure = storage.settle_rollback(Err(Failure::new(code::IO, "disk full")), &moved, &files.join("retired/0")).unwrap_err();
        assert_eq!(failure.code, code::IO);
        // The newer packs are back, the previous set was not touched, nothing is left for the next start to decide.
        assert_eq!(read(&files, "packs/game.pak"), "v1");
        assert_eq!(read(&files, "packs.previous/game.pak"), "v0");
        assert!(!files.join("retired").exists());
    }

    #[test]
    fn a_committed_rollback_keeps_the_set_it_left_as_the_previous_one() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        let moved = rollback_before_commit(&files);
        // A leftover of an earlier interrupted swap does not get in the way.
        write_file(&files.join("packs.previous.old/stale.pak"), b"stale");
        let storage = DirectStorage::new(files.clone(), None);
        storage.settle_rollback(Ok(()), &moved, &files.join("retired/0")).unwrap();
        assert_eq!(read(&files, "packs/game.pak"), "v0");
        assert_eq!(read(&files, "packs.previous/game.pak"), "v1");
        assert!(!files.join("retired").exists() && !files.join("packs.previous.old").exists());
    }

    #[test]
    fn a_previous_set_that_cannot_be_replaced_stays_instead_of_being_lost() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        let moved = rollback_before_commit(&files);
        // The set rolled back from is not where it should be: the old previous set is still there afterwards.
        fs::remove_dir_all(files.join("retired/0")).unwrap();
        let storage = DirectStorage::new(files.clone(), None);
        storage.settle_rollback(Ok(()), &moved, &files.join("retired/0")).unwrap();
        assert_eq!(read(&files, "packs.previous/game.pak"), "v0");
        assert!(!files.join("packs.previous.old").exists());
    }

    #[test]
    fn the_previous_set_of_another_game_build_is_dropped_and_a_usable_one_is_not() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs.previous/game.pak"), b"v0");
        let record = PacksApplied { game_version: "0.1.8".into(), packs_version: "0.1.8".into() };
        let new_build = DirectStorage::new(files.clone(), Some("0.1.9".into()));
        let same_build = DirectStorage::new(files.clone(), Some("0.1.8".into()));
        assert!(!same_build.drop_unusable_previous_packs(Some(&record)));
        assert!(files.join("packs.previous/game.pak").is_file());
        assert!(new_build.drop_unusable_previous_packs(Some(&record)));
        assert!(!files.join("packs.previous").exists());
        // Without a set nothing happens; a set without a record is not usable.
        assert!(!new_build.drop_unusable_previous_packs(Some(&record)));
        write_file(&files.join("packs.previous/game.pak"), b"v0");
        assert!(same_build.drop_unusable_previous_packs(None));
    }

    #[test]
    fn an_unknown_game_build_keeps_the_previous_set() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs.previous/game.pak"), b"v0");
        let record = PacksApplied { game_version: "0.1.8".into(), packs_version: "0.1.8".into() };
        let unknown = DirectStorage::new(files.clone(), None);
        assert!(!unknown.drop_unusable_previous_packs(Some(&record)));
        assert!(!unknown.drop_unusable_previous_packs(None));
        assert!(files.join("packs.previous/game.pak").is_file());
    }

    #[test]
    fn a_rollback_without_a_previous_set_changes_nothing() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs/game.pak"), b"v1");
        let storage = DirectStorage::new(files.clone(), None);
        assert_eq!(storage.rollback_packs().unwrap_err().code, code::NO_PREVIOUS);
        assert_eq!(read(&files, "packs/game.pak"), "v1");
        assert!(!files.join("retired").exists() && !files.join("packs.swap").exists());
    }

    #[test]
    fn a_rollback_interrupted_after_moving_the_packs_is_undone_at_the_next_start() {
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        // The process died after `packs` went to retired/0 and before the previous set came in.
        write_file(&files.join("retired/0/game.pak"), b"v1");
        write_file(&files.join("retired/.journal"), b"0\tpacks\n");
        write_file(&files.join("packs.previous/game.pak"), b"apk game");
        write_file(&files.join("packs.swap/game.pak"), b"apk game");
        DirectStorage::new(files.clone(), None).tidy();
        assert_eq!(read(&files, "packs/game.pak"), "v1");
        assert_eq!(read(&files, "packs.previous/game.pak"), "apk game");
        assert!(!files.join("retired").exists() && !files.join("packs.swap").exists());
    }

    #[test]
    fn the_lock_of_a_dead_game_does_not_block_the_rollback_of_the_packs() {
        // The real check reads /proc for the game's process; the fake proc folder case that does block is
        // `nothing_is_written_while_the_game_runs`, which shares `game_running_in` with `rollback_packs`.
        let dir = tempfile::tempdir().unwrap();
        let files = dir.path().join("files");
        write_file(&files.join("packs/game.pak"), b"v1");
        write_file(&files.join("packs.previous/game.pak"), b"v0");
        write_file(&files.join(GAME_LOCK), b"1");
        DirectStorage::new(files.clone(), None).rollback_packs().unwrap();
        assert_eq!(read(&files, "packs/game.pak"), "v0");
    }

    #[test]
    fn the_records_follow_the_sets() {
        let packs = |game: &str, packs: &str| PacksApplied { game_version: game.into(), packs_version: packs.into() };
        // Never sent before: the previous set is the build's own packs.
        let (now, kept) = records_after_send(None, Some("0.1.8"), "0.1.9", true);
        assert_eq!(now, packs("0.1.8", "0.1.9"));
        assert_eq!(kept, Some(packs("0.1.8", "0.1.8")));
        // Sent before for this build: that is the previous one; for another build it does not count.
        assert_eq!(records_after_send(Some(&now), Some("0.1.8"), "0.1.10", true).1, Some(packs("0.1.8", "0.1.9")));
        assert_eq!(records_after_send(Some(&now), Some("0.1.9"), "0.1.10", true).1, Some(packs("0.1.9", "0.1.9")));
        assert_eq!(records_after_send(Some(&now), Some("0.1.8"), "0.1.10", false).1, None);
        // A rollback swaps; a set of another build is not one to go back to.
        let (mut applied, mut previous) = (Some(packs("0.1.8", "0.1.10")), Some(packs("0.1.8", "0.1.9")));
        swap_records(&mut applied, &mut previous);
        assert_eq!((applied.clone(), previous.clone()), (Some(packs("0.1.8", "0.1.9")), Some(packs("0.1.8", "0.1.10"))));
        assert!(previous_packs_usable(true, previous.as_ref(), Some("0.1.8")));
        assert!(!previous_packs_usable(true, previous.as_ref(), Some("0.1.9")));
        assert!(!previous_packs_usable(false, previous.as_ref(), Some("0.1.8")));
        assert!(!previous_packs_usable(true, None, Some("0.1.8")));
    }

    #[test]
    fn the_files_of_a_folder_end_with_the_record() {
        let dir = tempfile::tempdir().unwrap();
        let stage = staged(dir.path(), b"b");
        let names: Vec<String> = files_of(&stage).unwrap().into_iter().map(|(n, _)| n).collect();
        assert_eq!(names, ["base.pak", "ui_original/menu.png", "install.yaml"]);
    }
}
