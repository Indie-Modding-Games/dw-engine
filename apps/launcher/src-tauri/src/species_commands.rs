use std::path::Path;

use serde::Serialize;
use tauri::State;

use crate::failure::{code, Failure, Result};
use crate::log_line;
use crate::species::{LoadReport, Species, SpeciesStore};
use crate::AppState;

#[derive(Serialize)]
pub struct SpeciesView {
    species: Vec<Species>,
    report: Option<LoadReport>,
}

fn store(state: &AppState) -> SpeciesStore {
    SpeciesStore::new(&state.data_folder())
}

fn view(state: &AppState, language: &str) -> SpeciesView {
    let store = store(state);
    SpeciesView { species: store.list(language), report: store.load_report() }
}

#[tauri::command]
pub fn species_list(state: State<'_, AppState>, language: String) -> SpeciesView {
    view(&state, &language)
}

#[tauri::command]
pub async fn species_install(state: State<'_, AppState>, path: String, language: String) -> Result<SpeciesView> {
    let store = store(&state);
    log_line!("installing the species package {path}");
    let id = tauri::async_runtime::spawn_blocking(move || store.install(Path::new(&path)))
        .await
        .map_err(|e| Failure::new(code::IO, e.to_string()))?
        .inspect_err(|f| log_line!("the species package was refused: {f}"))?;
    log_line!("installed the species {id}");
    Ok(view(&state, &language))
}

#[tauri::command]
pub fn species_set_enabled(state: State<'_, AppState>, id: String, enabled: bool, language: String) -> Result<SpeciesView> {
    store(&state).set_enabled(&id, enabled)?;
    log_line!("the species {id} is {}", if enabled { "on" } else { "off" });
    Ok(view(&state, &language))
}

#[tauri::command]
pub fn species_move(state: State<'_, AppState>, id: String, step: isize, language: String) -> Result<SpeciesView> {
    store(&state).move_by(&id, step)?;
    Ok(view(&state, &language))
}

#[tauri::command]
pub fn species_remove(state: State<'_, AppState>, id: String, language: String) -> Result<SpeciesView> {
    store(&state).remove(&id)?;
    log_line!("removed the species {id}");
    Ok(view(&state, &language))
}
