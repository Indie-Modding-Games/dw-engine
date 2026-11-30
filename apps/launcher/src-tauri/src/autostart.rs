//! Android: the automatic start ("Inicio automático", Settings > Updates). When the app opens it looks for new team packs,
//! downloads them and enters the game; with no connection, or any failure on the way, it enters the game anyway; the
//! player can cancel at any step and stays in the launcher. The same switch exists in the game's own earlier launcher
//! screen (UserSettings::launcherAutoStart, apps/game/src/first_run_screen.cpp), which these rules follow. The steps run in
//! commands.rs (`auto_start`); the decisions are here, pure, so the desktop tests cover them.

use serde::Serialize;

/// The steps the page shows (Autoboot sketch: Buscar, Descargar, Entrar al juego).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
pub enum Step {
    Search,
    Download,
    Enter,
}

/// What the app knows when it opens.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Opening {
    /// Settings > Updates > Inicio automático.
    pub enabled: bool,
    /// The game's content is installed: without it there is nothing to enter, and the player must see the launcher.
    pub content_ready: bool,
    pub game_running: bool,
    /// Another task (an install, a download) is running.
    pub busy: bool,
    /// The automatic start already ran (or was cancelled) in this process: it runs once per opening of the app.
    pub already_ran: bool,
    /// The game handed the player back to this page a moment ago (RestartActivity): never send them straight back in.
    pub opened_by_game: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
pub enum Skip {
    Off,
    NoContent,
    GameRunning,
    Busy,
    AlreadyRan,
    ReturnedFromGame,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Plan {
    Run,
    Skip(Skip),
}

/// Does the automatic start run now? The checks are in the order the player would explain them.
pub fn plan(opening: Opening) -> Plan {
    if !opening.enabled {
        Plan::Skip(Skip::Off)
    } else if opening.already_ran {
        Plan::Skip(Skip::AlreadyRan)
    } else if opening.opened_by_game {
        Plan::Skip(Skip::ReturnedFromGame)
    } else if opening.game_running {
        Plan::Skip(Skip::GameRunning)
    } else if opening.busy {
        Plan::Skip(Skip::Busy)
    } else if !opening.content_ready {
        Plan::Skip(Skip::NoContent)
    } else {
        Plan::Run
    }
}

/// What the look for new packs found.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Found {
    /// Newer packs than the game carries.
    Newer,
    UpToDate,
    /// No answer: no connection, a server error, no release with packs for this phone, an unreadable answer.
    NoAnswer,
}

/// The step after the search. Only newer packs are downloaded; everything else goes into the game (the game never waits for
/// the network).
pub fn after_search(found: Found) -> Step {
    match found {
        Found::Newer => Step::Download,
        Found::UpToDate | Found::NoAnswer => Step::Enter,
    }
}

/// How the download ended.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Downloaded {
    Done,
    /// The player pressed Cancel.
    Cancelled,
    /// A failure (the connection dropped, a checksum or signature that did not match, no room).
    Failed,
}

/// What the automatic start does after the download: a failed one still enters (the packs the game has play as before),
/// a cancelled one stops and leaves the player in the launcher.
pub fn after_download(result: Downloaded) -> Option<Step> {
    match result {
        Downloaded::Done | Downloaded::Failed => Some(Step::Enter),
        Downloaded::Cancelled => None,
    }
}

/// "Descargar al avisar": the launcher found newer packs while it is open (not through the automatic start). Downloads them
/// by itself only when the player left that on and the game is not running.
pub fn download_on_notice(enabled: bool, newer: bool, game_running: bool, busy: bool) -> bool {
    enabled && newer && !game_running && !busy
}

#[cfg(test)]
mod tests {
    use super::*;

    const READY: Opening = Opening { enabled: true, content_ready: true, game_running: false, busy: false, already_ran: false, opened_by_game: false };

    #[test]
    fn it_runs_only_when_the_player_turned_it_on_and_there_is_a_game_to_enter() {
        assert_eq!(plan(READY), Plan::Run);
        assert_eq!(plan(Opening { enabled: false, ..READY }), Plan::Skip(Skip::Off));
        assert_eq!(plan(Opening { content_ready: false, ..READY }), Plan::Skip(Skip::NoContent));
        assert_eq!(plan(Opening { game_running: true, ..READY }), Plan::Skip(Skip::GameRunning));
        assert_eq!(plan(Opening { busy: true, ..READY }), Plan::Skip(Skip::Busy));
    }

    #[test]
    fn it_never_traps_the_player() {
        // Once per opening of the app: after Cancel, or after the game, the launcher stays.
        assert_eq!(plan(Opening { already_ran: true, ..READY }), Plan::Skip(Skip::AlreadyRan));
        // Handed back by the game: not sent into it again.
        assert_eq!(plan(Opening { opened_by_game: true, ..READY }), Plan::Skip(Skip::ReturnedFromGame));
        // Off wins over everything, so the reason the page shows is the switch.
        assert_eq!(plan(Opening { enabled: false, already_ran: true, opened_by_game: true, ..READY }), Plan::Skip(Skip::Off));
    }

    #[test]
    fn without_a_network_it_enters_anyway() {
        assert_eq!(after_search(Found::Newer), Step::Download);
        assert_eq!(after_search(Found::UpToDate), Step::Enter);
        assert_eq!(after_search(Found::NoAnswer), Step::Enter);
        assert_eq!(after_download(Downloaded::Done), Some(Step::Enter));
        assert_eq!(after_download(Downloaded::Failed), Some(Step::Enter));
    }

    #[test]
    fn cancel_stops_at_the_launcher() {
        assert_eq!(after_download(Downloaded::Cancelled), None);
    }

    #[test]
    fn download_on_notice_waits_for_the_player_s_switch_and_a_quiet_app() {
        assert!(download_on_notice(true, true, false, false));
        assert!(!download_on_notice(false, true, false, false));
        assert!(!download_on_notice(true, false, false, false));
        assert!(!download_on_notice(true, true, true, false));
        assert!(!download_on_notice(true, true, false, true));
    }
}
