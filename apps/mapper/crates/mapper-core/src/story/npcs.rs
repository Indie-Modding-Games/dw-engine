//! The NPC slots: adding and removing them, with their spawns in the entry section.

use super::*;

impl Mapper {
    /// An NPC record to copy for a new slot: the one selected, the map's last, or the first of
    /// the first map that has one.
    fn npc_template(&self) -> Option<Npc> {
        let map = self.map.as_ref()?;
        let selected = self
            .selection
            .and_then(Selection::npc_slot)
            .and_then(|slot| map.document.npcs.get(slot));
        if let Some(npc) = selected.or(map.document.npcs.last()) {
            return Some(npc.clone());
        }
        let content = self.content.as_ref()?;
        content
            .table
            .maps
            .iter()
            .filter(|entry| content.has_map(&entry.id))
            .find_map(|entry| {
                let document = dwe_map::load_map(content.vfs(), &entry.id).ok()?;
                document.npcs.first().cloned()
            })
    }
    /// Adds an NPC slot (a copy of the selected NPC, or of the map's last) on the ground under a
    /// canvas point, and makes the map's entry section spawn it. The map then saves whole.
    pub(crate) fn add_npc(&mut self, at: Option<Vec2>) {
        let Some(map) = &self.map else { return };
        if map.document.npcs.len() >= MOST_NPCS {
            self.messages
                .push(Message::Error(text::too_many_npcs().to_owned()));
            return;
        }
        let Some(mut npc) = self.npc_template() else {
            self.messages
                .push(Message::Error(text::no_npc_template().to_owned()));
            return;
        };
        if let Some(point) = at.and_then(|at| self.ground_under(at, npc.position)) {
            npc.position = point;
        }
        npc.waypoints.clear();
        npc.ai_sections = vec![-1; dwe_map::save::NPC_PATH_PARTS];
        let Some(map) = &self.map else { return };
        let before = map.document.npcs.clone();
        let mut after = before.clone();
        after.push(npc.clone());
        let slot = after.len() - 1;
        if let Some(map) = &mut self.map {
            map.history.begin_group();
        }
        self.record(Edit::NpcList { before, after });
        self.edit_entry_section(|block| {
            let at = spawn_place(block);
            let number = Expr::Number(i64::from(npc.type_id));
            let load = Stmt::new(StmtKind::Call(Expr::story_call(
                "load_species_model",
                vec![species_of(&npc).unwrap_or_else(|| number.clone())],
            )));
            let spawn = Stmt::with_comment(
                StmtKind::Call(Expr::story_call(
                    "spawn_npc",
                    vec![number, Expr::Number(slot as i64), Expr::Number(1)],
                )),
                "species, slot, autotalk",
            );
            block.insert(at, spawn);
            block.insert(at, load);
        });
        if let Some(map) = &mut self.map {
            map.history.end_group();
        }
        self.selection = Some(Selection::Npc(slot));
    }
    /// Removes the last NPC slot (the others keep their numbers, which the story names) and the
    /// spawns of that slot in the map's entry section.
    pub(crate) fn remove_npc(&mut self) {
        let Some(map) = &self.map else { return };
        let before = map.document.npcs.clone();
        let Some(slot) = before.len().checked_sub(1) else {
            return;
        };
        let mut after = before.clone();
        after.pop();
        if let Some(map) = &mut self.map {
            map.history.begin_group();
        }
        self.record(Edit::NpcList { before, after });
        let spawns = |block: &Block| has_spawn(block, slot);
        if self
            .entry_section_code()
            .is_some_and(|block| spawns(&block))
        {
            self.edit_entry_section(|block| remove_spawns(block, slot));
        }
        if let Some(map) = &mut self.map {
            map.history.end_group();
        }
        if self.selection.and_then(Selection::npc_slot) == Some(slot) {
            self.selection = None;
        }
    }
    /// The code of the map's entry section (script 0, the map's index).
    fn entry_section_code(&self) -> Option<Block> {
        let section = self.entry_section()?;
        self.shown_script(MAP_HEAD_SCRIPT)?
            .section(section)
            .map(|(_, _, block)| block.clone())
    }
    fn entry_section(&self) -> Option<u16> {
        let entry = self.map.as_ref()?.entry.as_ref()?;
        u16::try_from(entry.index)
            .ok()
            .filter(|_| entry.original_index)
    }
    /// Changes the map's entry section through the section editor's path (one undo step with
    /// the edit around it), keeping what the editor had open.
    fn edit_entry_section(&mut self, change: impl FnOnce(&mut Block)) {
        let Some(section) = self.entry_section() else {
            self.messages
                .push(Message::Error(text::no_entry_section().to_owned()));
            return;
        };
        let Some(mut code) = self.entry_section_code() else {
            return;
        };
        change(&mut code);
        let open = self.section.take();
        self.section = Some(OpenSection {
            script: MAP_HEAD_SCRIPT,
            section,
            routine: None,
            selected: None,
        });
        self.refresh_story();
        let code = dwe_story::write::block_text(&code);
        self.edit_story(StoryEdit::SetCode(code));
        self.section = open;
        self.refresh_story();
    }
    /// What the map's entry section needs to spawn an NPC slot (`spawn_npc(_, slot, _)`).
    pub(super) fn spawn_conditions(&self, slot: usize) -> Option<Vec<dwe_story::Expr>> {
        let entry = self
            .events()
            .iter()
            .find(|event| event.kind == EventKind::MapEntry)?;
        let script = self.shown_script(entry.script)?;
        let (_, file, block) = script.section(entry.section)?;
        let spawns = |stmt: &dwe_story::ast::Stmt| match &stmt.kind {
            dwe_story::ast::StmtKind::Call(call) => matches!(
                call.story_call_name(),
                Some(("spawn_npc", [_, number, _]))
                    if number.as_number() == i64::try_from(slot).ok()
            ),
            _ => false,
        };
        conditions_to(file, block, &spawns)
    }
}

/// Where a statement goes to run before a block ends: before its last top-level `return`.
/// Where a new NPC's spawn goes in an entry section: right after its `set_script` (at the top
/// when it has none), before any `if` or `return`, so that every way through the section spawns
/// it.
fn spawn_place(block: &Block) -> usize {
    block
        .iter()
        .position(|stmt| match &stmt.kind {
            StmtKind::Call(call) => call
                .story_call_name()
                .is_some_and(|(name, _)| name == "set_script"),
            _ => false,
        })
        .map_or(0, |index| index + 1)
}

/// The species of an NPC record by its id (its `digimon` field), which a module loads by.
fn species_of(npc: &Npc) -> Option<Expr> {
    npc.other
        .get("digimon")
        .and_then(|value| value.as_str())
        .map(|id| Expr::Str(id.to_owned()))
}

fn spawn_slot(stmt: &Stmt) -> Option<i64> {
    match &stmt.kind {
        StmtKind::Call(call) => match call.story_call_name()? {
            ("spawn_npc", [_, slot, ..]) => slot.as_number(),
            _ => None,
        },
        _ => None,
    }
}
fn has_spawn(block: &Block, slot: usize) -> bool {
    block.iter().any(|stmt| {
        spawn_slot(stmt) == Some(slot as i64)
            || edit::children(stmt)
                .into_iter()
                .any(|child| has_spawn(child, slot))
    })
}
fn remove_spawns(block: &mut Block, slot: usize) {
    block.retain(|stmt| spawn_slot(stmt) != Some(slot as i64));
    for stmt in block.iter_mut() {
        match &mut stmt.kind {
            StmtKind::If { arms, otherwise } => {
                for (_, body) in arms.iter_mut() {
                    remove_spawns(body, slot);
                }
                if let Some(body) = otherwise {
                    remove_spawns(body, slot);
                }
            }
            StmtKind::While { body, .. } | StmtKind::Do(body) => remove_spawns(body, slot),
            _ => {}
        }
    }
}
