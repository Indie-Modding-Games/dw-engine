//! The editor's model: the mounted content, the map shown and how it is shown. It changes only
//! through [`Mapper::apply`].

use std::collections::BTreeMap;
use std::path::PathBuf;

use dwe_map::document::RawVec3;
use dwe_map::places::{Places, plan_places_save};
use dwe_map::save::{Problem, SaveMode, plan_save, write_changes};
use dwe_map::world::{self, Cell};
use dwe_map::{
    Background, CellKind, MapCamera, MapDocument, MapEntry, MapTable, Npc, StoryNames, TriggerBand,
    TriggerBands, Warp,
};
use dwe_pack::{GameContent, GameFolders, Vfs};
use dwe_story::save::plan_story_save;
use dwe_story::{LoadedScript, MapEvents, StoryProblem};
use glam::{Vec2, Vec3};

use crate::action::{Action, PendingChoice};
use crate::browser::{GroupBy, MapGroup, group_maps};
use crate::edit::{CellChange, Drafts, Edit, History};
use crate::layers::{Layer, LayerSet};
use crate::overlay::MapOverlay;
use crate::story::{OpenSection, StoryContent, npc_count_changed};
use crate::targets::{SaveTarget, Settings, create_mod_pack, writable_targets};
use crate::tools::{self, Drag, Modifiers, Selection, Tool};
use crate::view::View;

mod content;
mod edits;
mod navigation;
mod pointer;
mod saving;
mod selection;

/// How near a marker the pointer picks it, in canvas pixels.
pub(crate) const PICK_RADIUS: f32 = 10.0;
/// How far from its NPC a new path point goes when no point is given, in world units.
const NEW_POINT_OFFSET: i32 = 200;

/// The mounted content and its map table.
#[derive(Debug)]
pub struct Content {
    pub folders: GameFolders,
    pub game: GameContent,
    pub table: MapTable,
}

impl Content {
    pub fn mount(folders: GameFolders) -> Result<Self, String> {
        let game = GameContent::mount(&folders).map_err(|error| error.to_string())?;
        let table = dwe_map::load_map_table(&game.vfs).map_err(|error| error.to_string())?;
        Ok(Self {
            folders,
            game,
            table,
        })
    }

    pub fn vfs(&self) -> &Vfs {
        &self.game.vfs
    }

    /// Whether the packs have the map's data.
    pub fn has_map(&self, id: &str) -> bool {
        dwe_map::load::map_data_id(id).is_ok_and(|data| self.vfs().contains(&data))
    }
}

/// The map shown and edited.
#[derive(Debug)]
pub struct OpenMap {
    /// The map as edited.
    pub document: MapDocument,
    /// The map as the stack gave it when it was opened or saved last: what a save compares with.
    pub loaded: MapDocument,
    pub history: History,
    pub entry: Option<MapEntry>,
    pub camera: MapCamera,
    pub overlay: MapOverlay,
    pub backgrounds: Vec<Background>,
    /// The story, lines, doors and toilet edited, until a save.
    pub drafts: Drafts,
    /// The doors and the toilet as the table gives them.
    pub places: Places,
    /// What runs the map's sections (with the drafts).
    pub events: MapEvents,
    /// The scripts the map and the section editor show, as they run with the drafts.
    pub scripts: BTreeMap<u16, LoadedScript>,
}

impl OpenMap {
    pub fn background_size(&self) -> Vec2 {
        self.camera.desc().background_size
    }

    /// Whether the map has changes not saved.
    pub fn is_dirty(&self) -> bool {
        self.history.is_dirty()
    }
}

/// What lies under the cursor.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Hover {
    pub background: Vec2,
    /// The point of the ground (y = 0) under the cursor, in world space.
    pub world: Vec3,
    pub cell: Cell,
    pub value: u8,
    pub kind: CellKind,
    pub band: Option<TriggerBand>,
}

impl Hover {
    /// The same point in the original's axes, as the documents store positions.
    pub fn original(&self) -> Vec3 {
        world::from_original_axes(self.world)
    }
}

/// A message for the status bar.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Message {
    Info(String),
    Error(String),
}

#[derive(Debug, Default)]
pub struct Mapper {
    pub content: Option<Content>,
    pub map: Option<OpenMap>,
    pub view: View,
    pub layers: LayerSet,
    /// The trigger bands of the content (`field/triggers`), the original's without one.
    pub bands: TriggerBands,
    /// The labels of the story's triggers and variables (`story/names`).
    pub story_names: StoryNames,
    /// The story modules, patches and lines of the content.
    pub story: StoryContent,
    /// The section open in the section editor.
    pub section: Option<OpenSection>,
    pub variant: String,
    pub hover: Option<Hover>,
    pub filter: String,
    pub group_by: GroupBy,
    /// The maps shown before, for Back.
    pub history: Vec<String>,
    pub messages: Vec<Message>,
    /// Grows whenever the map or its background changes, so the interface knows when to load
    /// the background image again.
    pub revision: u64,

    pub tool: Tool,
    /// The brush's side in cells.
    pub brush_size: i32,
    /// The raw collision value the tools paint.
    pub paint_value: u8,
    pub selection: Option<Selection>,
    /// The gesture in progress on the canvas.
    pub drag: Option<Drag>,
    /// The folder of the pack saves go to.
    pub target: Option<PathBuf>,
    /// What a save found last (errors stop it).
    pub save_problems: Vec<Problem>,
    /// What the last save found in the story drafts (errors stop it).
    pub story_problems: Vec<StoryProblem>,
    /// Grows with every save written, so the interface can ask a connected game to reload.
    pub saves: u64,
    /// An action that waits for an answer about unsaved changes.
    pub pending: Option<Box<Action>>,
    /// Set when the editor may close.
    pub quit: bool,
    pub settings: Settings,
    /// Where the settings are kept; None keeps them in memory (the tests).
    pub settings_file: Option<PathBuf>,
    /// The open section's timeline.
    pub timeline: crate::timeline::Timeline,
    /// The World view's graph.
    pub world: crate::world::WorldState,
}

impl Mapper {
    pub fn new() -> Self {
        Self {
            variant: "day".to_owned(),
            brush_size: 1,
            paint_value: tools::WALL,
            ..Self::default()
        }
    }

    /// An editor that keeps its settings in a file.
    pub fn with_settings(file: PathBuf) -> Self {
        let settings = Settings::load(&file);
        Self {
            settings,
            settings_file: Some(file),
            ..Self::new()
        }
    }

    /// Whether the map shown has changes not saved.
    pub fn is_dirty(&self) -> bool {
        self.map.as_ref().is_some_and(OpenMap::is_dirty)
    }

    /// Whether a save makes a connected game read the map again (on unless turned off).
    pub fn reload_on_save(&self) -> bool {
        self.settings.reload_on_save.unwrap_or(true)
    }

    pub fn apply(&mut self, action: Action) {
        if action.leaves_map() && self.is_dirty() && !self.reopens_shown_map(&action) {
            self.pending = Some(Box::new(action));
            return;
        }
        self.dispatch(action);
    }

    /// Each action to the step that does it.
    fn dispatch(&mut self, action: Action) {
        match action {
            Action::OpenContent(folders) => self.open_content(folders),
            Action::ReloadContent => self.reload_content(false),
            Action::OpenMap(id) => self.open_map_fitted(&id),
            Action::OpenMapAtExit { map, exit } => self.open_map_at_exit(&map, exit),
            Action::FollowExit(exit) => self.follow_exit(exit),
            Action::Back => self.back(),
            Action::SetLayer(layer, shown) => self.layers.set(layer, shown),
            Action::SetVariant(variant) => self.set_variant(variant),
            Action::SetCanvasSize(size) => self.view.set_canvas(size),
            Action::Pan(delta) => self.view.pan(delta),
            Action::Zoom { factor, anchor } => self.view.zoom_at(factor, anchor),
            Action::FitView => self.fit(),
            Action::Hover(position) => self.hover = position.and_then(|at| self.hover_at(at)),
            Action::Click(position) => self.click(position),
            Action::SetFilter(filter) => self.filter = filter,
            Action::SetGroupBy(group_by) => self.group_by = group_by,
            Action::SetTool(tool) => self.set_tool(tool),
            Action::SetBrushSize(size) => self.brush_size = size.clamp(1, 5),
            Action::SetPaintValue(value) => self.paint_value = value,
            Action::Select(selection) => self.selection = selection,
            Action::PointerDown { at, modifiers } => self.pointer_down(at, modifiers),
            Action::PointerMove(at) => self.pointer_move(at),
            Action::PointerUp => self.pointer_up(),
            Action::BeginEdit => self.group_edits(true),
            Action::EndEdit => self.group_edits(false),
            Action::Undo => self.step_history(true),
            Action::Redo => self.step_history(false),
            Action::SetWarp(warp) => self.set_warp(warp),
            Action::PaintRect { from, to, value } => self.paint_rect(from, to, value),
            Action::MoveWorldNode { id, to } => self.move_world_node(&id, to),
            Action::ResetWorldLayout => self.reset_world_layout(),
            Action::Connect(connect) => _ = self.connect(&connect),
            Action::NewMap(new) => _ = self.create_map(&new),
            Action::DeleteMap(id) => _ = self.delete_map(&id),
            Action::RenameMap { id, name } => _ = self.rename_map(&id, &name),
            Action::SetNpc { slot, npc } => self.set_npc(slot, npc),
            Action::AddWaypoint { slot, at } => self.add_waypoint(slot, at),
            Action::RemoveWaypoint { slot, part } => self.remove_waypoint(slot, part),
            Action::MoveWaypoint { slot, part, later } => self.move_waypoint(slot, part, later),
            Action::Rotate(angle) => self.rotate(angle),
            Action::CenterSelection => self.center_selection(),
            Action::AddNpc(at) => self.add_npc(at),
            Action::RemoveNpc => self.remove_npc(),
            Action::SetDoor { slot, door } => self.set_door(slot, door),
            Action::SetToilet(toilet) => self.set_toilet(toilet),
            Action::OpenSection { script, section } => self.open_section(script, section),
            Action::CloseSection => self.section = None,
            Action::OpenRoutine(routine) => self.open_routine(routine),
            Action::SelectStmt(path) => self.select_stmt(path),
            Action::EditStory(change) => self.edit_story(change),
            Action::ShowTimeline(shown) => self.timeline.shown = shown,
            Action::SetPlayhead(frame) => self.timeline.playhead = frame.max(0.0),
            Action::SelectCue(path) => self.select_cue(path),
            Action::SetCuePoint { path, at } => self.set_cue_point(&path, at),
            Action::SetCueFrames { path, frames } => self.set_cue_frames(&path, frames),
            Action::MoveCue { path, later } => self.move_cue(&path, later),
            Action::AddCue { kind, at } => self.add_cue(kind, at),
            Action::SetText { key, text } => self.set_text(&key, &text),
            Action::OpenAdjacentMap { later } => self.open_adjacent_map(later),
            Action::Revert => self.revert(),
            Action::SetDwxPath(path) => self.set_dwx_path(path),
            Action::DeleteSelection => self.delete_selection(),
            Action::SetTarget(root) => self.set_target(root),
            Action::CreateModPack { folder, id } => self.create_mod_pack(&folder, &id),
            Action::Save(mode) => _ = self.save(mode),
            Action::SetReloadOnSave(on) => self.set_reload_on_save(on),
            Action::Quit => self.quit = true,
            Action::Resolve(choice) => self.resolve(choice),
        }
    }
}
