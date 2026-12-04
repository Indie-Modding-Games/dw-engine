//! The panels around the canvas: the menus and layer bar, the map browser, the inspector, the
//! events and details of the map shown, the live link and the status bar.

use dwe_map::CellKind;
use dwe_map::save::SaveMode;
use dwe_pack::GameFolders;
use eframe::egui;
use mapper_core::{Action, GroupBy, Layer, Message, TargetKind, text};
use mapper_live::{Command, LogLevel, StoryState, StoryWrite};

use crate::app::MapperApp;
use crate::dialogs::NewPack;

mod browser;
mod details;
mod live;
mod status;
mod top_bar;

pub use browser::browser;
pub use details::details;
use live::live_details;
pub use status::status_bar;
use top_bar::target_kind;
pub use top_bar::top_bar;
