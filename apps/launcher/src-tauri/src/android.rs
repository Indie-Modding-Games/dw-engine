//! The launcher on Android: the game is the second Activity (`DweActivity`, process `:game`) of the same app
//! (`com.indiemoddinggames.dwe`), not a program the launcher unpacks. What the launcher does with it, through a small
//! Kotlin plugin (`GamePlugin.kt`): read the app's own version (PackageManager) and open the game's Activity (an
//! explicit intent inside the app). The design is in docs/architecture/android-launcher-bridge.md.

use serde::Deserialize;
use tauri::plugin::{Builder, TauriPlugin};
use tauri::AppHandle;

use crate::failure::{code, Failure, Result};

pub const GAME_PACKAGE: &str = "com.indiemoddinggames.dwe";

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
                let handle = api.register_android_plugin("org.indie_modding_games.dwe_launcher", "GamePlugin")?;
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

/// What the launcher's own app says about itself: where its programs are and the extractor version of the `dwx`
/// it carries (the same pair a desktop game package carries as `bin/dwx` and `EXTRACTOR_VERSION`).
#[derive(Debug, Clone, Default, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct Environment {
    pub native_library_dir: String,
    pub extractor_version: Option<i32>,
}

/// The name Android gives the launcher's own `dwx` in its native library folder (`jniLibs/arm64-v8a/libdwx.so`).
pub const DWX_LIBRARY: &str = "libdwx.so";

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
/// run programs from there; docs/architecture/android-launcher-bridge.md). Missing when the APK was built without it.
pub fn dwx_path(environment: &Environment) -> Result<std::path::PathBuf> {
    let dwx = std::path::Path::new(&environment.native_library_dir).join(DWX_LIBRARY);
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

/// Opens the game's Activity inside this app. The game goes back to the launcher by itself (RestartActivity) when it
/// ends or finds no content.
pub fn launch_game(app: &AppHandle) -> Result<()> {
    #[cfg(target_os = "android")]
    {
        use tauri::Manager;
        let handle = app.try_state::<Handle>().ok_or_else(|| Failure::new(code::GAME_FAILED, "no plugin"))?;
        return handle
            .0
            .run_mobile_plugin::<serde_json::Value>("launchGame", ())
            .map(|_| ())
            .map_err(|e| Failure::new(code::GAME_FAILED, e.to_string()));
    }
    #[cfg(not(target_os = "android"))]
    {
        let _ = app;
        Err(Failure::new(code::UNSUPPORTED, "launch"))
    }
}
