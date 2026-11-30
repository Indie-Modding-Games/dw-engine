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
use std::time::{Duration, SystemTime, UNIX_EPOCH};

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
    // A link is never a report (it could lead out of the reports folder): the check does not follow it.
    if fs::symlink_metadata(&folder).is_ok_and(|meta| meta.is_dir()) {
        Ok((name, folder))
    } else {
        Err(Failure::new(code::NO_REPORTS, name))
    }
}

/// How long a zip stays in the share folder: long enough for the app that received it to read it, short enough that
/// the cache does not keep a player's report for days.
const SHARE_KEEP: Duration = Duration::from_secs(10 * 60);

/// Zips the report into `<cache>/reports/<name>.<unix millis>.zip` (a name of its own each time, so a share still
/// being read is never overwritten; the zips older than `SHARE_KEEP` are deleted first) and returns the zip's path.
pub fn zip_report(reports: &Path, cache: &Path, name: Option<&str>) -> Result<PathBuf> {
    let (name, folder) = pick(reports, name)?;
    let share = fresh_share_folder(cache)?;
    let target = share.join(format!("{name}.{}.zip", unix_millis()));
    if let Err(failure) = write_zip(&folder, &name, &target) {
        let _ = fs::remove_file(&target);
        return Err(failure);
    }
    Ok(target)
}

/// The report a zip made by `zip_report` holds (`<name>.<millis>.zip`), if its name says so.
pub fn report_of_zip(zip: &Path) -> Option<String> {
    let stem = zip.file_stem()?.to_str()?;
    let (name, millis) = stem.rsplit_once('.')?;
    (!name.is_empty() && millis.bytes().all(|b| b.is_ascii_digit())).then(|| name.to_string())
}

fn unix_millis() -> u128 {
    SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_millis())
}

/// `<cache>/reports/` (the only folder the FileProvider exposes), created, with what is old in it deleted.
fn fresh_share_folder(cache: &Path) -> Result<PathBuf> {
    let share = cache.join(SHARE_FOLDER);
    fs::create_dir_all(&share)?;
    prune_share_folder(&share, SystemTime::now(), SHARE_KEEP);
    Ok(share)
}

/// Deletes what is directly inside the share folder and is older than `keep`, and anything that is not a plain file
/// (the folder only ever holds the zips written here; a folder or a link in it is not ours and is removed, never
/// followed). Best effort.
fn prune_share_folder(share: &Path, now: SystemTime, keep: Duration) {
    let Ok(entries) = fs::read_dir(share) else { return };
    for entry in entries.flatten() {
        let Ok(kind) = entry.file_type() else { continue };
        let path = entry.path();
        if kind.is_file() {
            let age = entry.metadata().and_then(|m| m.modified()).ok().and_then(|at| now.duration_since(at).ok());
            // A time that cannot be read, or that is in the future, counts as new: it is kept until it can be judged.
            if age.is_some_and(|age| age >= keep) {
                let _ = fs::remove_file(&path);
            }
        } else if kind.is_dir() {
            let _ = fs::remove_dir_all(&path);
        } else {
            let _ = fs::remove_file(&path);
        }
    }
}

/// Run at every start of the launcher (Android): deletes the old zips of the share folder in the cache, so a report or
/// the logs do not stay there until the next share.
pub fn clear_shared(cache: &Path) {
    prune_share_folder(&cache.join(SHARE_FOLDER), SystemTime::now(), SHARE_KEEP);
}

/// The start of the name of the logs' zip (`dwe-logs.<unix millis>.zip`).
pub const LOGS_ZIP: &str = "dwe-logs";

/// Zips the files directly inside the logs folder (the launcher's log and the game's output; not folders) into
/// `<cache>/reports/dwe-logs.<unix millis>.zip`, as `logs/<file>`, and returns its path. `NO_LOGS` when there is no file to share.
pub fn zip_logs(logs: &Path, cache: &Path) -> Result<PathBuf> {
    let mut files: Vec<PathBuf> = fs::read_dir(logs)
        .map(|entries| entries.flatten().filter(|e| e.file_type().is_ok_and(|k| k.is_file())).map(|e| e.path()).collect())
        .unwrap_or_default();
    files.sort();
    if files.is_empty() {
        return Err(Failure::new(code::NO_LOGS, ""));
    }
    let target = fresh_share_folder(cache)?.join(format!("{LOGS_ZIP}.{}.zip", unix_millis()));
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

/// Start of the launcher (Android): clears the share zips that are old enough ([`clear_shared`]); no cache folder, nothing to do.
#[cfg(target_os = "android")]
pub fn clear_shared_cache() {
    if let Ok(cache) = cache_folder() {
        clear_shared(&cache);
    }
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
            let stem = report_of_zip(&zip).unwrap_or_default();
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

    /// A file in the share folder whose modification time is `age` ago.
    fn share_file(cache: &Path, name: &str, age: Duration) -> PathBuf {
        let path = cache.join("reports").join(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        let file = File::create(&path).unwrap();
        file.set_modified(SystemTime::now() - age).unwrap();
        path
    }

    #[test]
    fn zips_the_chosen_report_under_a_name_of_its_own_and_drops_only_the_old_zips() {
        let dir = tempfile::tempdir().unwrap();
        report(dir.path(), "20261130-141502-a", &[("state.yaml", "map: a"), ("sub/log.txt", "line")]);
        let cache = tempfile::tempdir().unwrap();
        let old = share_file(cache.path(), "old.zip", SHARE_KEEP + Duration::from_secs(5));
        let recent = share_file(cache.path(), "recent.zip", Duration::from_secs(30));
        let zip = zip_report(dir.path(), cache.path(), None).unwrap();
        assert_eq!(zip.parent().unwrap(), cache.path().join("reports"), "directly inside the share folder");
        assert_eq!(report_of_zip(&zip).as_deref(), Some("20261130-141502-a"));
        assert!(!old.exists(), "an old zip goes");
        assert!(recent.exists(), "a share that may still be read stays");
        // A second share of the same report does not overwrite the first.
        std::thread::sleep(Duration::from_millis(5));
        let again = zip_report(dir.path(), cache.path(), None).unwrap();
        assert_ne!(again, zip);
        assert!(zip.is_file() && again.is_file());
        let mut archive = zip::ZipArchive::new(File::open(&zip).unwrap()).unwrap();
        let mut names: Vec<String> = archive.file_names().map(str::to_string).collect();
        names.sort();
        assert_eq!(names, ["20261130-141502-a/state.yaml", "20261130-141502-a/sub/log.txt"]);
        let mut text = String::new();
        archive.by_name("20261130-141502-a/sub/log.txt").unwrap().read_to_string(&mut text).unwrap();
        assert_eq!(text, "line");
    }

    #[test]
    fn zips_the_files_of_the_logs_folder_into_the_share_folder() {
        let logs = tempfile::tempdir().unwrap();
        fs::write(logs.path().join("launcher.log"), "one").unwrap();
        fs::write(logs.path().join("game.log"), "two").unwrap();
        fs::create_dir_all(logs.path().join("sub")).unwrap();
        fs::write(logs.path().join("sub/deep.log"), "no").unwrap();
        let cache = tempfile::tempdir().unwrap();
        // An old report's zip goes; a stray folder or one that is not ours is not kept either.
        let old = share_file(cache.path(), "20261130-141502-a.123.zip", SHARE_KEEP + Duration::from_secs(5));
        fs::create_dir_all(cache.path().join("reports/stray")).unwrap();
        let zip = zip_logs(logs.path(), cache.path()).unwrap();
        assert_eq!(zip.parent().unwrap(), cache.path().join("reports"));
        assert!(zip.file_name().unwrap().to_string_lossy().starts_with(LOGS_ZIP));
        assert_eq!(report_of_zip(&zip).as_deref(), Some(LOGS_ZIP));
        assert!(!old.exists() && !cache.path().join("reports/stray").exists());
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
    fn clear_shared_deletes_the_old_zips_and_keeps_the_recent_ones() {
        let cache = tempfile::tempdir().unwrap();
        let old = share_file(cache.path(), "a.1.zip", SHARE_KEEP + Duration::from_secs(60));
        let recent = share_file(cache.path(), "b.2.zip", Duration::from_secs(60));
        clear_shared(cache.path());
        assert!(!old.exists() && recent.exists());
        // No share folder is no error and creates nothing.
        let empty = tempfile::tempdir().unwrap();
        clear_shared(empty.path());
        assert!(!empty.path().join("reports").exists());
    }

    #[test]
    fn the_report_of_a_zip_is_read_from_its_name() {
        assert_eq!(report_of_zip(Path::new("/c/reports/20261130-141502-pewter_city.1764511000123.zip")).as_deref(), Some("20261130-141502-pewter_city"));
        assert_eq!(report_of_zip(Path::new("/c/reports/old.zip")), None);
        assert_eq!(report_of_zip(Path::new("/c/reports/x.12a.zip")), None);
    }

    #[cfg(unix)]
    #[test]
    fn a_link_is_not_a_report_and_is_not_followed_into_the_zip() {
        use std::os::unix::fs::symlink;
        let outside = tempfile::tempdir().unwrap();
        fs::write(outside.path().join("secret.txt"), "secret").unwrap();
        let dir = tempfile::tempdir().unwrap();
        report(dir.path(), "20261130-141502-a", &[("state.yaml", "x")]);
        symlink(outside.path(), dir.path().join("20261130-150000-link")).unwrap();
        let cache = tempfile::tempdir().unwrap();
        // The link is neither listed, nor picked by name, nor the newest.
        assert_eq!(list(dir.path()).len(), 1);
        assert_eq!(zip_report(dir.path(), cache.path(), Some("20261130-150000-link")).unwrap_err().code, code::NO_REPORTS);
        // A link inside a report is left out of its zip.
        symlink(outside.path().join("secret.txt"), dir.path().join("20261130-141502-a/secret.txt")).unwrap();
        symlink(outside.path(), dir.path().join("20261130-141502-a/dir")).unwrap();
        let zip = zip_report(dir.path(), cache.path(), None).unwrap();
        let archive = zip::ZipArchive::new(File::open(&zip).unwrap()).unwrap();
        assert_eq!(archive.file_names().collect::<Vec<_>>(), ["20261130-141502-a/state.yaml"]);
    }

    #[test]
    fn a_folder_not_named_by_the_game_has_no_date() {
        assert_eq!(created("mine"), "");
        assert_eq!(created("2026113x-141502-a"), "");
        assert_eq!(created("20261130-141502"), "2026-11-30 14:15:02");
    }
}
