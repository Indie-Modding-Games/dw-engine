//! The story of the map shown (apps/docs/modules/apps/mapper.md, "Events"): its events, the section
//! open in the section editor and the edits of its code, its dialogue lines, its doors and toilet
//! and its NPC slots, kept as drafts beside the map until a save writes them as a story patch of
//! the target pack ([`dwe_story::save`]).

use std::collections::BTreeMap;

use dwe_map::places::Places;
use dwe_map::table::{MapDoor, MapToilet};
use dwe_map::{MapDocument, Npc};
use dwe_pack::Vfs;
use dwe_story::edit::{self, StmtPath};
use dwe_story::events::MAP_HEAD_SCRIPT;
use dwe_story::file::{Section, SectionBody};
use dwe_story::needs::{Need, conditions, conditions_to, needs, path_conditions};
use dwe_story::save::starting_patch;
use dwe_story::script::{StoryPatches, read_module};
use dwe_story::texts::{ENGLISH, split_key};
use dwe_story::{
    Block, Event, EventKind, Expr, LoadedScript, MapEvents, ScriptDraft, Stmt, StmtKind, StoryFile,
    StoryFileSource, StoryTexts,
};
use glam::Vec2;

use crate::edit::Edit;
use crate::session::{Mapper, Message};
use crate::text;
use crate::tools::Selection;

mod lines;
mod npcs;
mod places;
mod section;
mod test_event;

/// The most NPC slots a map has (the map file holds at most 8 records).
pub const MOST_NPCS: usize = 8;
/// The pack name drafts start with when no target is chosen yet (a save names the file after
/// the target).
const NO_TARGET_PACK: &str = "mapper";

/// The story of the mounted content, read once a mount.
#[derive(Debug, Default)]
pub struct StoryContent {
    pub patches: StoryPatches,
    pub texts: StoryTexts,
    /// The modules read, by script (None: the stack has none).
    modules: BTreeMap<u16, Option<(StoryFileSource, StoryFile)>>,
}

impl StoryContent {
    pub fn load(vfs: &Vfs) -> Self {
        Self {
            patches: StoryPatches::load(vfs),
            texts: StoryTexts::new(ENGLISH),
            modules: BTreeMap::new(),
        }
    }

    /// Reads a script's module and its text table, once.
    fn read(&mut self, vfs: &Vfs, script: u16) -> Vec<String> {
        if self.modules.contains_key(&script) {
            return Vec::new();
        }
        let (module, problems) = read_module(vfs, script);
        self.modules.insert(script, module);
        self.texts.load_table(vfs, &text_table(script));
        problems
    }

    /// A script as it runs with `patches`, read once (its problems are left out: the map that
    /// shows it reports them).
    pub(crate) fn loaded(
        &mut self,
        vfs: &Vfs,
        script: u16,
        patches: &StoryPatches,
    ) -> LoadedScript {
        self.read(vfs, script);
        let module = self.modules.get(&script).cloned().flatten();
        LoadedScript::with_module(script, module, patches)
    }
}

/// The text table of a script's lines: `story_<nnn>`.
pub fn text_table(script: u16) -> String {
    format!("story_{script:03}")
}

/// The section open in the section editor.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct OpenSection {
    pub script: u16,
    pub section: u16,
    /// A routine of the file that runs the section, shown instead of the section's own code.
    pub routine: Option<String>,
    pub selected: Option<StmtPath>,
}

/// A change to the code shown in the section editor.
#[derive(Clone, Debug, PartialEq)]
pub enum StoryEdit {
    /// Puts a statement before the one at a path (after the last one when past it).
    Insert {
        at: StmtPath,
        stmt: Stmt,
    },
    Replace {
        at: StmtPath,
        stmt: Stmt,
    },
    Remove(StmtPath),
    /// Swaps a statement with the next one or the previous one.
    Move {
        at: StmtPath,
        later: bool,
    },
    /// Sets an arm's condition of the `if` at a path (or a loop's).
    SetCondition {
        at: StmtPath,
        arm: usize,
        condition: Expr,
    },
    /// The code as typed in the Lua editor.
    SetCode(String),
    /// Takes the section out of the draft: it runs as the packs have it.
    Revert,
}

/// What "Test event" does in a connected game.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct TestPlan {
    pub map: String,
    /// The story writes that get past the section's early ends.
    pub writes: Vec<Need>,
    /// The conditions none of the writes makes hold, as the editor says them.
    pub others: Vec<String>,
    /// Where the player goes (`place` operands), when the event has a place.
    pub place: Option<String>,
    /// Whether the event runs on the confirm button (a confirm cell or an NPC).
    pub press: bool,
    /// Whether the writes also reach the line chosen in the section editor.
    pub to_selected: bool,
}

impl Mapper {
    /// The pack drafts are for: the target's, or a placeholder.
    pub fn story_pack(&self) -> String {
        self.current_target()
            .map_or_else(|| NO_TARGET_PACK.to_owned(), |target| target.id)
    }

    /// The patches of the stack with the drafts of the map shown in their place.
    pub(crate) fn shown_patches(&self) -> StoryPatches {
        let (Some(content), Some(map)) = (&self.content, &self.map) else {
            return self.story.patches.clone();
        };
        let pack = self.story_pack();
        let mut patches = self.story.patches.clone();
        for draft in map.drafts.scripts.values() {
            patches = patches.with_draft(content.vfs(), &pack, &draft.file);
        }
        patches
    }

    /// The scripts the map shows or the editor opened, as they run with the drafts, and its
    /// events, built again after a change.
    pub(crate) fn refresh_story(&mut self) {
        let Some(content) = &self.content else { return };
        let Some(map) = &self.map else { return };
        let mut wanted: Vec<u16> = vec![MAP_HEAD_SCRIPT];
        wanted.extend(map.events.map_script);
        wanted.extend(map.drafts.scripts.keys().copied());
        wanted.extend(self.section.as_ref().map(|open| open.script));
        let vfs = content.vfs();
        let mut problems = Vec::new();
        for &script in &wanted {
            problems.extend(self.story.read(vfs, script));
        }
        let patches = self.shown_patches();
        let story = &mut self.story;
        let mut scripts = BTreeMap::new();
        let Some(map) = &mut self.map else { return };
        let events = MapEvents::build_with(
            |script| {
                problems.extend(story.read(vfs, script));
                let module = story.modules.get(&script).cloned().flatten();
                let loaded = LoadedScript::with_module(script, module, &patches);
                scripts.insert(script, loaded.clone());
                loaded
            },
            &content.table,
            &self.bands,
            &map.document,
            map.entry.as_ref(),
        );
        for script in wanted {
            scripts.entry(script).or_insert_with(|| {
                let module = story.modules.get(&script).cloned().flatten();
                LoadedScript::with_module(script, module, &patches)
            });
        }
        map.events = events;
        map.scripts = scripts;
        for problem in problems {
            self.messages.push(Message::Error(problem));
        }
    }

    /// A script as it runs with the drafts (the map's, the open one's and the drafted ones).
    pub fn shown_script(&self, script: u16) -> Option<&LoadedScript> {
        self.map.as_ref()?.scripts.get(&script)
    }

    /// The events of the map shown.
    pub fn events(&self) -> &[Event] {
        self.map.as_ref().map_or(&[], |map| &map.events.events)
    }
}

/// Whether a map's document and drafts change the NPC list (the map then saves whole: patches
/// name NPCs by place).
pub fn npc_count_changed(loaded: &MapDocument, document: &MapDocument) -> bool {
    loaded.npcs.len() != document.npcs.len()
}
