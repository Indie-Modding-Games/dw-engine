use std::fs;
use std::path::Path;
use std::time::UNIX_EPOCH;

use serde::Serialize;

use super::yaml;

/// One thing the game left out when it loaded the species, and why (kind: pruned, disabled,
/// conflict or fallback).
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct LoadNote {
    pub kind: String,
    pub what: String,
    pub why: String,
}

/// load_report.yaml, which the game writes each time it starts.
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct LoadReport {
    /// When the game wrote it, in seconds since 1970.
    pub written: Option<u64>,
    pub notes: Vec<LoadNote>,
}

pub fn parse(text: &str) -> Vec<LoadNote> {
    let root = yaml::parse(text);
    let field = |note: &yaml::Node, key: &str| note.text_of(key).unwrap_or_default().to_string();
    let notes = root.get("notes").map_or(&[][..], yaml::Node::items);
    notes.iter().map(|note| LoadNote { kind: field(note, "kind"), what: field(note, "what"), why: field(note, "why") }).collect()
}

pub fn read(file: &Path) -> Option<LoadReport> {
    let text = fs::read_to_string(file).ok()?;
    let written = fs::metadata(file).and_then(|m| m.modified()).ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map(|d| d.as_secs());
    Some(LoadReport { written, notes: parse(&text) })
}
