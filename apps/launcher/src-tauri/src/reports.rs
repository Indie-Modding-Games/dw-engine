//! Bug reports on Android (docs/modules/apps/launcher.md, "Bug reports"): the game writes each report into
//! `<files>/reports/<YYYYMMDD-HHMMSS>-<map>/` (apps/game/src/bug_reporter.cpp); the launcher lists them and zips the one
//! the player chooses into the app's cache, where the Kotlin plugin hands it to the system's share sheet through the
//! FileProvider (`cache/reports/` is the only folder it exposes, res/xml/file_paths.xml). The logic here takes its two
//! folders as arguments, so it is tested on any system; only the commands (below) need Android. The launcher's logs
//! (Settings › Advanced › Logs) go the same way: `zip_logs` puts the files of the logs folder into the same cache folder.

use serde::Serialize;
use std::fs::{self, File};
use std::io;
use std::path::{Path, PathBuf};

use crate::failure::{code, Failure, Result};

/// The folder of the zips the share sheet reads, inside the app's cache folder.
const SHARE_FOLDER: &str = "reports";

/// One report of the game, as the page shows it.
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct Report {
    /// The folder's name: `20261130-141502-pewter_city`.
    pub name: String,
    /// "2026-11-30 14:15:02" read from the name; empty when the folder was not named by the game.
    pub created: String,
    /// What the report weighs, in bytes.
    pub bytes: u64,
    pub files: u32,
}

/// The reports, newest first (the names start with the date, so the name order is the date order).
pub fn list(reports: &Path) -> Vec<Report> {
    let Ok(entries) = fs::read_dir(reports) else { return Vec::new() };
    let mut found: Vec<Report> = entries
        .flatten()
        .filter(|entry| entry.file_type().is_ok_and(|kind| kind.is_dir()))
        .filter_map(|entry| {
            let name = entry.file_name().into_string().ok()?;
            let (bytes, files) = measure(&entry.path());
            Some(Report { created: created(&name), name, bytes, files })
        })
        .collect();
    found.sort_by(|a, b| b.name.cmp(&a.name));
    found
}

/// "20261130-141502-map" to "2026-11-30 14:15:02".
fn created(name: &str) -> String {
    let (Some(day), Some(clock)) = (name.get(..8), name.get(9..15)) else { return String::new() };
    let digits = |text: &str| text.bytes().all(|b| b.is_ascii_digit());
    if !digits(day) || !digits(clock) || name.as_bytes()[8] != b'-' {
        return String::new();
    }
    format!("{}-{}-{} {}:{}:{}", &day[..4], &day[4..6], &day[6..], &clock[..2], &clock[2..4], &clock[4..])
}

fn measure(folder: &Path) -> (u64, u32) {
    let mut total = (0, 0);
    let Ok(entries) = fs::read_dir(folder) else { return total };
    for entry in entries.flatten() {
        let Ok(kind) = entry.file_type() else { continue };
        if kind.is_file() {
            total.0 += entry.metadata().map_or(0, |m| m.len());
            total.1 += 1;
        } else if kind.is_dir() {
            let inner = measure(&entry.path());
            total = (total.0 + inner.0, total.1 + inner.1);
        }
    }
    total
}

/// A name the player's page may ask for: one folder name, never a path.
fn valid_name(name: &str) -> bool {
    !name.is_empty() && name != "." && name != ".." && !name.contains(['/', '\\', '\0', ':'])
}

/// The folder of the report asked for (the newest when no name is given), which must exist under `reports/`.
fn pick(reports: &Path, name: Option<&str>) -> Result<(String, PathBuf)> {
    let name = match name {
        Some(name) if !valid_name(name) => return Err(Failure::new(code::IO, format!("not a report name: {name}"))),
        Some(name) => name.to_string(),
        None => list(reports).into_iter().next().ok_or_else(|| Failure::new(code::NO_REPORTS, ""))?.name,
    };
    let folder = reports.join(&name);
    if folder.is_dir() {
        Ok((name, folder))
    } else {
        Err(Failure::new(code::NO_REPORTS, name))
    }
}

/// Zips the report into `<cache>/reports/<name>.zip` (the earlier zips are deleted first: one is kept at a time) and
/// returns the zip's path.
pub fn zip_report(reports: &Path, cache: &Path, name: Option<&str>) -> Result<PathBuf> {
    let (name, folder) = pick(reports, name)?;
    let share = fresh_share_folder(cache)?;
    let target = share.join(format!("{name}.zip"));
    if let Err(failure) = write_zip(&folder, &name, &target) {
        let _ = fs::remove_file(&target);
        return Err(failure);
    }
    Ok(target)
}

/// `<cache>/reports/`, emptied: one zip is kept at a time, and it is the only kind of thing the FileProvider exposes.
fn fresh_share_folder(cache: &Path) -> Result<PathBuf> {
    let share = cache.join(SHARE_FOLDER);
    if share.exists() {
        fs::remove_dir_all(&share)?;
    }
    fs::create_dir_all(&share)?;
    Ok(share)
}

/// The zip of the logs the launcher shares.
pub const LOGS_ZIP: &str = "dwe-logs.zip";

/// Zips the files directly inside the logs folder (the launcher's log and the game's output; not folders) into
/// `<cache>/reports/dwe-logs.zip`, as `logs/<file>`, and returns its path. `NO_LOGS` when there is no file to share.
pub fn zip_logs(logs: &Path, cache: &Path) -> Result<PathBuf> {
    let mut files: Vec<PathBuf> = fs::read_dir(logs)
        .map(|entries| entries.flatten().filter(|e| e.file_type().is_ok_and(|k| k.is_file())).map(|e| e.path()).collect())
        .unwrap_or_default();
    files.sort();
    if files.is_empty() {
        return Err(Failure::new(code::NO_LOGS, ""));
    }
    let target = fresh_share_folder(cache)?.join(LOGS_ZIP);
    let written = (|| -> Result<()> {
        let mut writer = zip::ZipWriter::new(File::create(&target)?);
        let options = zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Deflated);
        for file in &files {
            writer.start_file(format!("logs/{}", file.file_name().unwrap_or_default().to_string_lossy()), options).map_err(zip_failure)?;
            io::copy(&mut File::open(file)?, &mut writer)?;
        }
        writer.finish().map_err(zip_failure)?;
        Ok(())
    })();
    if let Err(failure) = written {
        let _ = fs::remove_file(&target);
        return Err(failure);
    }
    Ok(target)
}

fn zip_failure(error: zip::result::ZipError) -> Failure {
    Failure::new(code::IO, error.to_string())
}

fn write_zip(folder: &Path, root: &str, target: &Path) -> Result<()> {
    let mut writer = zip::ZipWriter::new(File::create(target)?);
    let options = zip::write::SimpleFileOptions::default().compression_method(zip::CompressionMethod::Deflated);
    add_folder(&mut writer, folder, root, options)?;
    writer.finish().map_err(zip_failure)?;
    Ok(())
}

fn add_folder(writer: &mut zip::ZipWriter<File>, folder: &Path, prefix: &str, options: zip::write::SimpleFileOptions) -> Result<()> {
    let mut entries: Vec<_> = fs::read_dir(folder)?.flatten().collect();
    entries.sort_by_key(|entry| entry.file_name());
    for entry in entries {
        let entry_name = format!("{prefix}/{}", entry.file_name().to_string_lossy());
        let kind = entry.file_type()?;
        if kind.is_dir() {
            add_folder(writer, &entry.path(), &entry_name, options)?;
        } else if kind.is_file() {
            writer.start_file(entry_name, options).map_err(zip_failure)?;
            io::copy(&mut File::open(entry.path())?, writer)?;
        }
    }
    Ok(())
}

/// Where the game keeps its reports on Android: the app's `files/reports` (the game's user data folder).
#[cfg(target_os = "android")]
fn reports_folder() -> PathBuf {
    crate::android_content::files_folder().join("reports")
}

/// The app's cache folder (Context.getCacheDir(), put in the environment by MainActivity.kt).
#[cfg(target_os = "android")]
fn cache_folder() -> Result<PathBuf> {
    std::env::var_os(crate::android::CACHE_ENV).map(PathBuf::from).ok_or_else(|| Failure::new(code::IO, "no cache folder"))
}

/// What the Settings page shows: the reports of the game, newest first. Android only.
#[tauri::command]
pub async fn list_reports() -> Result<Vec<Report>> {
    #[cfg(target_os = "android")]
    {
        tauri::async_runtime::spawn_blocking(|| list(&reports_folder())).await.map_err(|e| Failure::new(code::IO, e.to_string()))
    }
    #[cfg(not(target_os = "android"))]
    Err(Failure::new(code::UNSUPPORTED, "reports"))
}

/// Zips a report (the newest when `name` is empty) and opens the system's share sheet on it; `title` is the sheet's title.
/// Answers the report shared. Android only.
#[tauri::command]
pub async fn share_report(app: tauri::AppHandle, name: Option<String>, title: Option<String>) -> Result<Report> {
    #[cfg(target_os = "android")]
    {
        let (zip, report) = tauri::async_runtime::spawn_blocking(move || {
            let reports = reports_folder();
            let zip = zip_report(&reports, &cache_folder()?, name.as_deref())?;
            let stem = zip.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
            let report = list(&reports).into_iter().find(|r| r.name == stem);
            Ok::<_, Failure>((zip, report))
        })
        .await
        .map_err(|e| Failure::new(code::IO, e.to_string()))??;
        crate::android::share_file(&app, &zip, "application/zip", title.as_deref())?;
        report.ok_or_else(|| Failure::new(code::NO_REPORTS, ""))
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = (app, name, title);
        Err(Failure::new(code::UNSUPPORTED, "reports"))
    }
}

/// Zips the launcher's logs and opens the system's share sheet on them (Android has no folder to open); `title` is
/// the sheet's title. Android only.
#[tauri::command]
pub async fn share_logs(app: tauri::AppHandle, state: tauri::State<'_, crate::AppState>, title: Option<String>) -> Result<()> {
    #[cfg(target_os = "android")]
    {
        let logs = crate::log::logs_folder(&state.settings.lock().unwrap().data_folder());
        let zip = tauri::async_runtime::spawn_blocking(move || zip_logs(&logs, &cache_folder()?))
            .await
            .map_err(|e| Failure::new(code::IO, e.to_string()))??;
        crate::android::share_file(&app, &zip, "application/zip", title.as_deref())
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = (app, state, title);
        Err(Failure::new(code::UNSUPPORTED, "logs"))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Read;

    fn report(root: &Path, name: &str, files: &[(&str, &str)]) {
        for (file, text) in files {
            let path = root.join(name).join(file);
            fs::create_dir_all(path.parent().unwrap()).unwrap();
            fs::write(path, text).unwrap();
        }
    }

    #[test]
    fn lists_newest_first_with_date_size_and_count() {
        let dir = tempfile::tempdir().unwrap();
        report(dir.path(), "20261129-090000-route", &[("state.yaml", "a")]);
        report(dir.path(), "20261130-141502-pewter_city", &[("state.yaml", "abc"), ("log.txt", "de")]);
        fs::write(dir.path().join("stray.txt"), "x").unwrap();
        let found = list(dir.path());
        assert_eq!(found.iter().map(|r| r.name.as_str()).collect::<Vec<_>>(), ["20261130-141502-pewter_city", "20261129-090000-route"]);
        assert_eq!(found[0], Report { name: found[0].name.clone(), created: "2026-11-30 14:15:02".into(), bytes: 5, files: 2 });
    }

    #[test]
    fn no_folder_or_no_reports_is_an_empty_list() {
        let dir = tempfile::tempdir().unwrap();
        assert!(list(&dir.path().join("missing")).is_empty());
        assert!(list(dir.path()).is_empty());
        assert_eq!(zip_report(dir.path(), dir.path(), None).unwrap_err().code, code::NO_REPORTS);
    }

    #[test]
    fn a_name_that_is_not_the_folder_of_a_report_is_refused() {
        let dir = tempfile::tempdir().unwrap();
        report(dir.path(), "20261130-141502-a", &[("state.yaml", "x")]);
        let cache = tempfile::tempdir().unwrap();
        for bad in ["", ".", "..", "../x", "a/b", "a\\b", "C:x"] {
            assert_eq!(zip_report(dir.path(), cache.path(), Some(bad)).unwrap_err().code, code::IO, "{bad}");
        }
        assert_eq!(zip_report(dir.path(), cache.path(), Some("20261130-000000-none")).unwrap_err().code, code::NO_REPORTS);
    }

    #[test]
    fn zips_the_chosen_report_and_drops_the_earlier_zips() {
        let dir = tempfile::tempdir().unwrap();
        report(dir.path(), "20261130-141502-a", &[("state.yaml", "map: a"), ("sub/log.txt", "line")]);
        let cache = tempfile::tempdir().unwrap();
        fs::create_dir_all(cache.path().join("reports")).unwrap();
        fs::write(cache.path().join("reports/old.zip"), "old").unwrap();
        let zip = zip_report(dir.path(), cache.path(), None).unwrap();
        assert_eq!(zip, cache.path().join("reports/20261130-141502-a.zip"));
        assert!(!cache.path().join("reports/old.zip").exists());
        let mut archive = zip::ZipArchive::new(File::open(&zip).unwrap()).unwrap();
        let mut names: Vec<String> = archive.file_names().map(str::to_string).collect();
        names.sort();
        assert_eq!(names, ["20261130-141502-a/state.yaml", "20261130-141502-a/sub/log.txt"]);
        let mut text = String::new();
        archive.by_name("20261130-141502-a/sub/log.txt").unwrap().read_to_string(&mut text).unwrap();
        assert_eq!(text, "line");
    }

    #[test]
    fn zips_the_files_of_the_logs_folder_and_shares_one_zip_at_a_time() {
        let logs = tempfile::tempdir().unwrap();
        fs::write(logs.path().join("launcher.log"), "one").unwrap();
        fs::write(logs.path().join("game.log"), "two").unwrap();
        fs::create_dir_all(logs.path().join("sub")).unwrap();
        fs::write(logs.path().join("sub/deep.log"), "no").unwrap();
        let cache = tempfile::tempdir().unwrap();
        // A report's zip from before goes: the share folder holds one file.
        fs::create_dir_all(cache.path().join("reports")).unwrap();
        fs::write(cache.path().join("reports/20261130-141502-a.zip"), "old").unwrap();
        let zip = zip_logs(logs.path(), cache.path()).unwrap();
        assert_eq!(zip, cache.path().join("reports").join(LOGS_ZIP));
        assert_eq!(fs::read_dir(cache.path().join("reports")).unwrap().count(), 1);
        let mut archive = zip::ZipArchive::new(File::open(&zip).unwrap()).unwrap();
        let mut names: Vec<String> = archive.file_names().map(str::to_string).collect();
        names.sort();
        assert_eq!(names, ["logs/game.log", "logs/launcher.log"]);
        let mut text = String::new();
        archive.by_name("logs/launcher.log").unwrap().read_to_string(&mut text).unwrap();
        assert_eq!(text, "one");
    }

    #[test]
    fn no_logs_is_not_an_empty_zip() {
        let cache = tempfile::tempdir().unwrap();
        let empty = tempfile::tempdir().unwrap();
        assert_eq!(zip_logs(empty.path(), cache.path()).unwrap_err().code, code::NO_LOGS);
        assert_eq!(zip_logs(&empty.path().join("missing"), cache.path()).unwrap_err().code, code::NO_LOGS);
        assert!(!cache.path().join("reports").exists(), "nothing is created for nothing");
    }

    #[test]
    fn a_folder_not_named_by_the_game_has_no_date() {
        assert_eq!(created("mine"), "");
        assert_eq!(created("2026113x-141502-a"), "");
        assert_eq!(created("20261130-141502"), "2026-11-30 14:15:02");
    }
}
