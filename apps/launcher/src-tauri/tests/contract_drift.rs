use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};

use dwe_launcher::android::contract::{self, command};
use dwe_launcher::store::EXTRACTOR_VERSION_FILE;

const ANDROID_SOURCES: &str = "gen/android/app/src/main";
const KOTLIN_PACKAGE_DIR: &str = "java/org/indiemoddinggames/dwe";

fn crate_dir() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
}

fn repo_dir() -> PathBuf {
    crate_dir().join("../../..")
}

fn android_file(relative: &str) -> String {
    read(&crate_dir().join(ANDROID_SOURCES).join(relative))
}

fn kotlin_file(name: &str) -> String {
    android_file(&format!("{KOTLIN_PACKAGE_DIR}/{name}"))
}

fn read(path: &Path) -> String {
    fs::read_to_string(path).unwrap_or_else(|e| panic!("{}: {e}", path.display()))
}

fn quoted_constants(text: &str, prefix: &str) -> BTreeMap<String, String> {
    text.lines()
        .filter_map(|line| line.trim().strip_prefix(prefix))
        .filter_map(|rest| {
            let (name, value) = rest.split_once('=')?;
            let value = value.trim().trim_end_matches(';').trim();
            let value = value.strip_prefix('"')?.strip_suffix('"')?;
            let name = name.split(':').next()?.trim();
            Some((name.to_string(), value.to_string()))
        })
        .collect()
}

fn kotlin_contract() -> BTreeMap<String, String> {
    quoted_constants(&kotlin_file("Contract.kt"), "const val ")
}

#[test]
fn the_kotlin_contract_mirrors_the_rust_one() {
    let kotlin = kotlin_contract();
    let rust = [
        ("FILES_ENV", contract::FILES_ENV),
        ("CACHE_ENV", contract::CACHE_ENV),
        ("LIBS_ENV", contract::LIBS_ENV),
        ("GAME_ENV", contract::GAME_ENV),
        ("GAME_AVAILABLE", contract::GAME_AVAILABLE),
        ("SHARE_FOLDER", contract::SHARE_FOLDER),
        ("EXTRACTOR_VERSION_ASSET", EXTRACTOR_VERSION_FILE),
    ];
    for (name, value) in rust {
        assert_eq!(kotlin.get(name).map(String::as_str), Some(value), "Contract.kt {name}");
    }
}

#[test]
fn every_plugin_command_is_a_kotlin_command() {
    let plugin = kotlin_file(&format!("{}.kt", contract::PLUGIN_CLASS));
    assert!(plugin.contains(&format!("class {}(", contract::PLUGIN_CLASS)));
    assert!(plugin.contains(&format!("package {}", contract::GAME_PACKAGE)));
    for name in command::ALL {
        assert!(plugin.contains(&format!("fun {name}(invoke: Invoke)")), "GamePlugin.kt has no command {name}");
    }
    assert_eq!(plugin.matches("@Command").count(), command::ALL.len(), "a Kotlin command the Rust contract does not name");
}

#[test]
fn the_manifest_and_the_share_paths_use_the_contract() {
    let kotlin = kotlin_contract();
    let manifest = android_file("AndroidManifest.xml");
    assert!(manifest.contains(&format!("android:process=\"{}\"", contract::GAME_PROCESS_SUFFIX)));
    assert!(manifest.contains(&format!("${{applicationId}}{}", kotlin["FILE_PROVIDER_SUFFIX"])));
    assert!(manifest.contains(&format!("<action android:name=\"{}\" />", kotlin["ACTION_PLAY"])));
    let paths = android_file("res/xml/file_paths.xml");
    assert!(paths.contains(&format!("path=\"{}/\"", contract::SHARE_FOLDER)));
}

#[test]
fn the_game_activity_answers_the_same_play_contract() {
    let kotlin = kotlin_contract();
    let game = quoted_constants(&read(&repo_dir().join("android/src/org/indiemoddinggames/dwe/DweActivity.java")), "public static final String ");
    for name in ["ACTION_PLAY", "EXTRA_ARGS"] {
        assert_eq!(game.get(name), kotlin.get(name), "DweActivity.java {name}");
    }
    let packaging = read(&repo_dir().join("scripts/android.sh"));
    assert!(packaging.contains(&format!("assets/{}", kotlin["EXTRACTOR_VERSION_ASSET"])));
}
