//! The player's species packages (apps/docs/modding/species.md): installed in
//! `<data>/species/<author.name>/`, loaded by the game in the order of load_order.yaml.

mod catalog;
mod load_order;
mod report;
pub mod yaml;
mod zip_import;

use std::fs;
use std::path::{Path, PathBuf};

pub use catalog::Species;
pub use load_order::LoadOrder;
pub use report::{LoadNote, LoadReport};

use crate::failure::{code, Failure, Result};

pub const SPECIES_FOLDER: &str = "species";
pub const SPECIES_FILE: &str = "species.yaml";
pub const LOAD_ORDER_FILE: &str = "load_order.yaml";
pub const LOAD_REPORT_FILE: &str = "load_report.yaml";
pub const FORMAT: &str = "1";
const STAGING_FOLDER: &str = ".staging";
const ID_SEPARATOR: char = '.';
const MAX_ID_PART: usize = 64;

pub fn species_folder(data: &Path) -> PathBuf {
    data.join(SPECIES_FOLDER)
}

/// `author.name`: each part lowercase letters, digits and `_` (the game's SpeciesId).
pub fn is_species_id(id: &str) -> bool {
    let part = |p: &str| !p.is_empty() && p.len() <= MAX_ID_PART && p.bytes().all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'_');
    id.split_once(ID_SEPARATOR).is_some_and(|(author, name)| part(author) && part(name))
}

pub struct SpeciesStore {
    folder: PathBuf,
}

impl SpeciesStore {
    pub fn new(data: &Path) -> Self {
        Self { folder: species_folder(data) }
    }

    pub fn folder(&self) -> &Path {
        &self.folder
    }

    fn species(&self, id: &str) -> Result<PathBuf> {
        let folder = self.folder.join(id);
        if is_species_id(id) && fs::symlink_metadata(&folder).is_ok_and(|m| m.is_dir()) {
            Ok(folder)
        } else {
            Err(Failure::new(code::SPECIES_NOT_FOUND, id.to_string()))
        }
    }

    pub fn install(&self, package: &Path) -> Result<String> {
        let staging = self.folder.join(STAGING_FOLDER);
        let _ = fs::remove_dir_all(&staging);
        let staged = zip_import::stage(package, &staging);
        let installed = staged.and_then(|(root, id)| {
            let target = self.folder.join(&id);
            if target.exists() {
                fs::remove_dir_all(&target)?;
            }
            fs::rename(&root, &target)?;
            self.load_order().enable(&id, true)?;
            Ok(id)
        });
        let _ = fs::remove_dir_all(&staging);
        installed
    }

    pub fn set_enabled(&self, id: &str, enabled: bool) -> Result<()> {
        self.species(id)?;
        self.load_order().enable(id, enabled)
    }

    pub fn remove(&self, id: &str) -> Result<()> {
        let folder = self.species(id)?;
        fs::remove_dir_all(folder)?;
        self.load_order().forget(id)
    }

    pub fn move_by(&self, id: &str, step: isize) -> Result<()> {
        self.species(id)?;
        self.load_order().move_by(id, step)
    }

    pub fn list(&self, language: &str) -> Vec<Species> {
        catalog::list(&self.folder, &self.load_order().read(), language)
    }

    pub fn load_report(&self) -> Option<LoadReport> {
        report::read(&self.folder.join(LOAD_REPORT_FILE))
    }

    fn load_order(&self) -> LoadOrder {
        LoadOrder::new(&self.folder)
    }
}

#[cfg(test)]
mod tests;
