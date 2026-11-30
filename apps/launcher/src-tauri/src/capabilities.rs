//! What each platform's launcher can do. The launcher is one program for every platform: the official
//! features (updates, channel, rollback, logs, disc, add-ons, language, requirements, bug reports) exist
//! everywhere, and each platform does them its own way. This is the single table of the places where the
//! way differs; `status` sends it to the page, which asks `can(name)` (ui/js/capabilities.js) instead of
//! asking which platform it runs on. Every flag here is read by the page.

use serde::Serialize;

#[derive(Serialize, Clone, Copy, Debug, PartialEq, Eq)]
pub struct Capabilities {
    /// A disc (or its archive) can be dropped on the window: the drop hints and overlay exist.
    pub drag_drop_disc: bool,
    /// The disc comes from the system's document picker (content URIs) instead of a file path.
    pub disc_from_documents: bool,
    /// The launcher can replace itself (the auto-update switch and its note). An APK cannot.
    pub launcher_self_replace: bool,
    /// Updates are a game package downloaded from the release (check, automatic game updates, going back
    /// to the previous game).
    pub game_package_update: bool,
    /// The game is inside the app, so updates and "go back" act on the team's packs.
    pub team_packs: bool,
    /// The computer-requirements help of a PC: the graphics diagnosis steps, the maker's driver pages,
    /// Windows Update and the graphics-step reset.
    pub desktop_requirements: bool,
    /// The data folder can be changed (on Android it is the app's own folder).
    pub data_folder_change: bool,
    /// "Logs" opens the logs folder (on Android there is no folder: the logs are shared).
    pub open_logs_folder: bool,
    /// The custom images section works (on Android it waits for the content bridge).
    pub custom_images: bool,
}

const DESKTOP: Capabilities = Capabilities {
    drag_drop_disc: true,
    disc_from_documents: false,
    launcher_self_replace: true,
    game_package_update: true,
    team_packs: false,
    desktop_requirements: true,
    data_folder_change: true,
    open_logs_folder: true,
    custom_images: true,
};

const ANDROID: Capabilities = Capabilities {
    drag_drop_disc: false,
    disc_from_documents: true,
    launcher_self_replace: false,
    game_package_update: false,
    team_packs: true,
    desktop_requirements: false,
    data_folder_change: false,
    open_logs_folder: false,
    custom_images: false,
};

/// The capabilities of a platform, by the first part of its key (`manifest::platform_key`: `windows-x86_64`,
/// `linux-x86_64`, `darwin-aarch64`; `macos` is accepted too). Windows, Linux and macOS are the same table:
/// they differ only in how a thing is done, not in whether the page offers it. Anything that is not Android
/// is a computer.
pub fn capabilities_for(platform: &str) -> Capabilities {
    match platform.split('-').next().unwrap_or("") {
        "android" => ANDROID,
        "windows" | "linux" | "macos" | "darwin" => DESKTOP,
        _ => DESKTOP,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_computer_has_the_desktop_table() {
        for platform in ["windows-x86_64", "linux-x86_64", "linux-aarch64", "darwin-aarch64", "darwin-x86_64", "macos", "windows"] {
            assert_eq!(capabilities_for(platform), DESKTOP, "{platform}");
        }
    }

    #[test]
    fn desktop_keeps_everything_it_had() {
        let c = capabilities_for("windows-x86_64");
        assert!(c.drag_drop_disc && c.launcher_self_replace && c.game_package_update);
        assert!(c.desktop_requirements && c.data_folder_change && c.open_logs_folder && c.custom_images);
        assert!(!c.disc_from_documents && !c.team_packs);
    }

    #[test]
    fn android_drops_only_what_exists_for_computers() {
        let c = capabilities_for("android-aarch64");
        assert_eq!(c, ANDROID);
        assert!(!c.drag_drop_disc && !c.launcher_self_replace && !c.game_package_update);
        assert!(!c.desktop_requirements && !c.data_folder_change && !c.open_logs_folder && !c.custom_images);
        assert!(c.disc_from_documents && c.team_packs);
    }

    #[test]
    fn game_package_update_and_team_packs_are_never_both_or_neither() {
        for platform in ["windows-x86_64", "linux-x86_64", "darwin-aarch64", "android-aarch64"] {
            let c = capabilities_for(platform);
            assert_ne!(c.game_package_update, c.team_packs, "{platform}");
        }
    }

    #[test]
    fn serialises_with_the_names_the_page_reads() {
        let json = serde_json::to_value(capabilities_for("android-aarch64")).unwrap();
        for name in [
            "drag_drop_disc", "disc_from_documents", "launcher_self_replace", "game_package_update", "team_packs",
            "desktop_requirements", "data_folder_change", "open_logs_folder", "custom_images",
        ] {
            assert!(json.get(name).is_some_and(|v| v.is_boolean()), "{name}");
        }
        assert_eq!(json.as_object().unwrap().len(), 9);
    }
}
