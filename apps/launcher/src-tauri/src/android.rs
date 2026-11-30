//! The launcher on Android (ADR 0027, docs/architecture/android.md and android-launcher-bridge.md): the game is an
//! activity of the same app (`org.indiemoddinggames.dwe`: `DweActivity`, process `:game`) that answers the `PLAY`
//! action, not a program the launcher unpacks; `dwx` is the APK's `libdwx.so`, run from the library folder.
//! `MainActivity` puts the app's folders in the environment before the launcher starts; what needs the Android API
//! goes through a small Kotlin plugin (`GamePlugin.kt`): the app's own version, the game's activity, the file picker,
//! the Vulkan version and the GPU.

use serde::Deserialize;
use std::path::PathBuf;
use tauri::plugin::{Builder, TauriPlugin};
use tauri::AppHandle;

use crate::failure::{code, Failure, Result};
use crate::launch::{self, GraphicsFlags};
use crate::store::Game;

pub const GAME_PACKAGE: &str = "org.indiemoddinggames.dwe";

/// The app's private storage (Context.getFilesDir()).
pub const FILES_ENV: &str = "DWE_ANDROID_FILES";
/// The APK's extracted libraries (ApplicationInfo.nativeLibraryDir), the only place programs run from.
pub const LIBS_ENV: &str = "DWE_ANDROID_LIBS";
/// The app's cache folder (Context.getCacheDir()): where the bug report's zip waits for the share sheet.
pub const CACHE_ENV: &str = "DWE_ANDROID_CACHE";
/// "1" when an activity of the app answers the PLAY action and the game's library is in the APK.
pub const GAME_ENV: &str = "DWE_ANDROID_GAME";

pub fn files_dir() -> Option<PathBuf> {
    std::env::var_os(FILES_ENV).map(PathBuf::from)
}

pub fn libs_dir() -> Option<PathBuf> {
    std::env::var_os(LIBS_ENV).map(PathBuf::from)
}

pub fn game_available() -> bool {
    std::env::var_os(GAME_ENV).is_some_and(|value| value == "1")
}

/// A program of the APK: lib<name>.so in the library folder.
pub fn program(name: &str) -> PathBuf {
    libs_dir().unwrap_or_default().join(format!("lib{name}.so"))
}

/// What the launcher reads the disc with: the APK's own dwx, with the APK's version.
pub fn bundled_game() -> Option<Game> {
    Some(Game {
        dir: files_dir()?,
        version: env!("CARGO_PKG_VERSION").to_string(),
        commit: String::new(),
        extractor_version: None,
    })
}

/// What the system says about the app that holds the game (this one: always installed).
#[derive(Debug, Clone, Default, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct GameApp {
    pub installed: bool,
    pub version_name: Option<String>,
    pub version_code: Option<i64>,
}

#[cfg(target_os = "android")]
pub(crate) struct Handle(pub(crate) tauri::plugin::PluginHandle<tauri::Wry>);

/// The Kotlin plugin of the launcher's Android project (gen/android/.../GamePlugin.kt).
pub fn plugin() -> TauriPlugin<tauri::Wry> {
    Builder::new("game")
        .setup(|app, api| {
            #[cfg(target_os = "android")]
            {
                use tauri::Manager;
                let handle = api.register_android_plugin("org.indiemoddinggames.dwe", "GamePlugin")?;
                app.manage(Handle(handle));
            }
            #[cfg(not(target_os = "android"))]
            let _ = (app, api);
            Ok(())
        })
        .build()
}

/// The version of the app that holds the game. Not installed (or unreadable) on any other system.
pub fn game_app(app: &AppHandle) -> GameApp {
    #[cfg(target_os = "android")]
    {
        use tauri::Manager;
        if let Some(handle) = app.try_state::<Handle>() {
            match handle.0.run_mobile_plugin::<GameApp>("gameInfo", ()) {
                Ok(info) => return info,
                Err(error) => crate::log_line!("the game's app could not be looked up: {error}"),
            }
        }
    }
    #[cfg(not(target_os = "android"))]
    let _ = app;
    GameApp::default()
}

/// What the launcher's own app says about itself: the extractor version of the `dwx` it carries (what a desktop game
/// package carries as `EXTRACTOR_VERSION`; assets/EXTRACTOR_VERSION of the APK, written by scripts/android.sh).
#[derive(Debug, Clone, Default, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct Environment {
    pub extractor_version: Option<i32>,
}

#[cfg(target_os = "android")]
fn plugin_call<T: serde::de::DeserializeOwned>(app: &AppHandle, command: &str, args: serde_json::Value) -> Result<T> {
    use tauri::Manager;
    let handle = app.try_state::<Handle>().ok_or_else(|| Failure::new(code::IO, "no plugin"))?;
    handle.0.run_mobile_plugin(command, args).map_err(|e| Failure::new(code::IO, format!("{command}: {e}")))
}

pub fn environment(app: &AppHandle) -> Result<Environment> {
    #[cfg(target_os = "android")]
    {
        plugin_call(app, "environment", serde_json::Value::Null)
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        Err(Failure::new(code::UNSUPPORTED, "environment"))
    }
}

/// The launcher's own `dwx`: the program Android extracts from the APK next to the app's libraries (an app may only
/// run programs from there; docs/architecture/android.md). Missing when the APK was built without it.
pub fn dwx_path() -> Result<PathBuf> {
    let dwx = program("dwx");
    if dwx.is_file() {
        Ok(dwx)
    } else {
        Err(Failure::new(code::NO_GAME, format!("{} is not in the launcher's package", dwx.display())))
    }
}

/// A file the player picked with the system's file picker, open for reading.
pub struct PickedFile {
    pub file: std::fs::File,
    pub name: String,
    pub size: Option<u64>,
}

/// Opens what the picker returned (a `content://` address): its bytes, its display name and size.
pub fn open_picked(app: &AppHandle, uri: &str) -> Result<PickedFile> {
    #[cfg(target_os = "android")]
    {
        use std::os::fd::FromRawFd;
        #[derive(Deserialize)]
        struct Opened {
            fd: i32,
            name: Option<String>,
            size: Option<u64>,
        }
        let opened: Opened = plugin_call(app, "pickedOpen", serde_json::json!({ "uri": uri }))?;
        // The plugin detached it: this file owns it now and closes it.
        let file = unsafe { std::fs::File::from_raw_fd(opened.fd) };
        // A source with no display name (a `file://` address, only in the debug self-test) is named by its last segment.
        let name = opened.name.filter(|n| !n.is_empty()).unwrap_or_else(|| uri.rsplit('/').next().unwrap_or_default().to_string());
        Ok(PickedFile { file, name, size: opened.size })
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = (app, uri);
        Err(Failure::new(code::UNSUPPORTED, "picked file"))
    }
}

/// The Vulkan version the phone declares, encoded as Vulkan does (`system_check::vulkan_parts`); None if unknown.
pub fn declared_vulkan(app: &AppHandle) -> Option<u32> {
    #[cfg(target_os = "android")]
    {
        #[derive(Deserialize)]
        struct Declared {
            version: u32,
        }
        plugin_call::<Declared>(app, "vulkan", serde_json::Value::Null).ok().map(|d| d.version)
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        None
    }
}

/// The phone's GPU and the screen this window is on (GamePlugin.kt, `gpuInfo`); None off Android or when unreadable.
pub fn device_graphics(app: &AppHandle) -> Option<crate::graphics_preset::RawDevice> {
    #[cfg(target_os = "android")]
    {
        match plugin_call::<crate::graphics_preset::RawDevice>(app, "gpuInfo", serde_json::Value::Null) {
            Ok(device) => Some(device),
            Err(failure) => {
                crate::log_line!("the phone's GPU could not be read: {failure}");
                None
            }
        }
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        None
    }
}

/// Did the game hand the player back to this page (RestartActivity's intent) rather than the home screen's icon opening it?
pub fn opened_by_game(app: &AppHandle) -> bool {
    #[cfg(target_os = "android")]
    {
        #[derive(Deserialize)]
        #[serde(rename_all = "camelCase")]
        struct Opened {
            from_game: bool,
        }
        // Unknown: assume it was the game, so the automatic start never traps the player.
        plugin_call::<Opened>(app, "openedByGame", serde_json::Value::Null).map(|o| o.from_game).unwrap_or(true)
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        false
    }
}

/// Play: starts the game's activity with the `PLAY` action and the command line the PC launcher gives `dwe-game` (the
/// string array extra `org.indiemoddinggames.dwe.extra.ARGS`, ADR 0027). The graphics steps of the PC launcher, which
/// restart the game as another program, do not apply: the game's graphics preset is written to its settings before
/// (commands.rs, phone_graphics). The game goes back to the launcher by itself (RestartActivity) when it ends.
pub fn play(app: &AppHandle, game: &Game, data: &std::path::Path, own_data_folder: bool, graphics: GraphicsFlags, extra: &[String]) -> Result<()> {
    if !game_available() {
        return Err(Failure::new(code::GAME_UNAVAILABLE, ""));
    }
    let command = launch::command(game, data, own_data_folder, graphics, extra);
    let args: Vec<String> = command.get_args().map(|arg| arg.to_string_lossy().into_owned()).collect();
    start_game(app, &args).map_err(|error| Failure::new(code::GAME_FAILED, error))
}

#[allow(unused_variables)]
fn start_game(app: &AppHandle, args: &[String]) -> std::result::Result<(), String> {
    #[cfg(target_os = "android")]
    {
        use tauri::Manager;
        let handle = app.try_state::<Handle>().ok_or("no plugin")?;
        return handle
            .0
            .run_mobile_plugin::<serde_json::Value>("launchGame", serde_json::json!({ "args": args }))
            .map(|_| ())
            .map_err(|e| e.to_string());
    }
    #[cfg(not(target_os = "android"))]
    Err("not on Android".into())
}

/// Opens the system's share sheet on a file of the app's cache (`cache/reports/`, the only folder the FileProvider
/// exposes); `title` is the sheet's title. The Kotlin plugin refuses a file outside that folder.
#[cfg_attr(not(target_os = "android"), allow(unused_variables))]
pub fn share_file(app: &AppHandle, file: &std::path::Path, mime: &str, title: Option<&str>) -> Result<()> {
    #[cfg(target_os = "android")]
    {
        let args = serde_json::json!({ "path": file.to_string_lossy(), "mime": mime, "title": title });
        plugin_call::<serde_json::Value>(app, "shareFile", args).map(|_| ())
    }
    #[cfg(not(target_os = "android"))]
    Err(Failure::new(code::UNSUPPORTED, "share"))
}
