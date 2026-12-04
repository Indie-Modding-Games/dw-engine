//! Playing the section from the playhead in the connected game.

use super::*;

impl Mapper {
    /// What playing the open section in the game writes and where it puts the player first: the
    /// test plan of the map's event that runs it (or of the section alone when none does),
    /// without the confirm press, since `story_run` starts the section.
    pub fn play_plan(&self) -> Option<TestPlan> {
        let open = self.section.as_ref()?;
        let event = self
            .events()
            .iter()
            .find(|event| event.script == open.script && event.section == open.section)
            .cloned()
            .unwrap_or(Event {
                kind: EventKind::MapLoaded,
                script: open.script,
                section: open.section,
                cells: Vec::new(),
                exists: true,
                patched_by: None,
                jumps: Vec::new(),
            });
        let mut plan = self.test_plan(&event);
        plan.press = false;
        Some(plan)
    }

    /// The code "play from here" sends to start the open section at a statement of its own code,
    /// and where each of its lines comes from.
    pub fn play_from_here(&self, at: &StmtPath) -> Result<SentSection, String> {
        let open = self.section.as_ref().ok_or(text::no_section_open())?;
        if open.routine.is_some() {
            return Err(text::play_from_routine().to_owned());
        }
        let code = self.open_code().ok_or(text::no_section_open())?;
        let file = self.open_file().ok_or(text::no_section_open())?;
        let routines = routines_of(file);
        let sequence = Sequence::derive(code, &routines, &self.stage(), Some(at));
        let (body, origins) = sequence::play_from(code, at, &sequence);
        let mut patch = StoryFile::new_patch(open.script, text::play_header());
        patch
            .take_section(file, open.section)
            .map_err(|error| error.to_string())?;
        *patch
            .section_body_mut(open.section)
            .ok_or(text::no_section_open())? = body;
        patch.drop_unreached_routines();
        patch.has_routines = !patch.routines.is_empty();
        let written = patch.write();
        let reread = StoryFile::parse(&written).map_err(|error| error.to_string())?;
        let mut lines = BTreeMap::new();
        if let Some(block) = reread.section_block(open.section) {
            for (stmt, origin) in block.iter().zip(&origins) {
                if let Some(origin) = origin {
                    map_lines(stmt, origin, &mut lines);
                }
            }
        }
        Ok(SentSection {
            script: open.script,
            section: open.section,
            code: written,
            lines,
        })
    }
}

/// Records the line of a statement copied from `origin`, and of the statements inside it.
fn map_lines(stmt: &Stmt, origin: &StmtPath, lines: &mut BTreeMap<usize, StmtPath>) {
    if stmt.line != 0 {
        lines.entry(stmt.line).or_insert_with(|| origin.clone());
    }
    for (block, body) in edit::children(stmt).into_iter().enumerate() {
        for (index, inner) in body.iter().enumerate() {
            map_lines(inner, &origin.child(block, index), lines);
        }
    }
}
