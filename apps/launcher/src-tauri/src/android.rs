//! Android (docs/architecture/android.md): MainActivity puts the app's folders in the environment
//! before the launcher starts. dwx is in the APK's library folder; the game, when the APK has it,
//! is an activity of the same app that answers the PLAY action.

use std::path::{Path, PathBuf};

use crate::failure::{code, Failure, Result};
use crate::launch::{self, GraphicsFlags};
use crate::store::Game;

/// The app's private storage (Context.getFilesDir()).
pub const FILES_ENV: &str = "DWE_ANDROID_FILES";
/// The APK's extracted libraries (ApplicationInfo.nativeLibraryDir), the only place programs run from.
pub const LIBS_ENV: &str = "DWE_ANDROID_LIBS";
/// "1" when an activity of the app answers the PLAY action.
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

/// Play: the game's activity with the command line the PC launcher gives dwe-game. The graphics
/// steps of the PC launcher, which restart the game as another program, do not apply.
pub fn play(app: &tauri::AppHandle, game: &Game, data: &Path, own_data_folder: bool, graphics: GraphicsFlags, extra: &[String]) -> Result<()> {
    if !game_available() {
        return Err(Failure::new(code::GAME_UNAVAILABLE, ""));
    }
    let command = launch::command(game, data, own_data_folder, graphics, extra);
    let args = command.get_args().map(|arg| arg.to_string_lossy().into_owned()).collect();
    start_game(app, args).map_err(|error| Failure::new(code::GAME_FAILED, error))
}

/// Asks MainActivity to start the game's activity with this command line.
fn start_game(app: &tauri::AppHandle, args: Vec<String>) -> std::result::Result<(), String> {
    use tauri::Manager;
    let window = app.get_webview_window("main").ok_or("no launcher window")?;
    let (sender, receiver) = std::sync::mpsc::channel();
    window
        .with_webview(move |webview| {
            webview.jni_handle().exec(move |env, activity, _webview| {
                let started = (|| -> jni::errors::Result<bool> {
                    let strings = env.find_class("java/lang/String")?;
                    let array = env.new_object_array(args.len() as i32, strings, jni::objects::JObject::null())?;
                    for (index, arg) in args.iter().enumerate() {
                        let text = env.new_string(arg)?;
                        env.set_object_array_element(&array, index as i32, text)?;
                    }
                    env.call_method(activity, "startGame", "([Ljava/lang/String;)Z", &[jni::objects::JValue::Object(&array)])?.z()
                })();
                let _ = sender.send(started.map_err(|error| error.to_string()));
            })
        })
        .map_err(|error| error.to_string())?;
    match receiver.recv_timeout(std::time::Duration::from_secs(10)) {
        Ok(Ok(true)) => Ok(()),
        Ok(Ok(false)) => Err("no activity answers the PLAY action".into()),
        Ok(Err(error)) => Err(error),
        Err(_) => Err("the launcher's activity did not answer".into()),
    }
}
