//! The section open in the section editor and the edits of its code.

use super::*;

impl Mapper {
    /// Opens a section in the section editor (one no file has starts empty when edited).
    pub(crate) fn open_section(&mut self, script: u16, section: u16) {
        self.section = Some(OpenSection {
            script,
            section,
            routine: None,
            selected: None,
        });
        self.refresh_story();
    }
    /// The code the section editor shows: the open routine's or the section's.
    pub fn open_code(&self) -> Option<&Block> {
        let open = self.section.as_ref()?;
        let (_, file, block) = self.shown_script(open.script)?.section(open.section)?;
        match &open.routine {
            Some(name) => file.routine(name).map(|routine| &routine.body),
            None => Some(block),
        }
    }
    /// The file whose code the section editor shows.
    pub fn open_file(&self) -> Option<&StoryFile> {
        let open = self.section.as_ref()?;
        self.shown_script(open.script)?
            .section(open.section)
            .map(|(_, file, _)| file)
    }
    /// Who gives the open section: None for the module, else the patch (the draft says it is
    /// not saved).
    pub fn open_origin(&self) -> Option<String> {
        let open = self.section.as_ref()?;
        let map = self.map.as_ref()?;
        if map
            .drafts
            .scripts
            .get(&open.script)
            .is_some_and(|draft| draft.file.section(open.section).is_some())
        {
            return Some(format!("{} ({})", self.story_pack(), text::not_saved()));
        }
        self.shown_script(open.script)?.patched_by(open.section)
    }
    /// Changes the code shown in the section editor, in the target pack's draft of its script.
    pub(crate) fn edit_story(&mut self, change: StoryEdit) {
        let Some(open) = self.section.clone() else {
            return;
        };
        let pack = self.story_pack();
        let Some(map) = &self.map else { return };
        let before = map.drafts.scripts.get(&open.script).cloned();
        let mut draft = before.clone().unwrap_or_else(|| {
            let base = starting_patch(&self.story.patches, &pack, open.script);
            ScriptDraft {
                file: base.clone(),
                base,
            }
        });
        if draft.file.section(open.section).is_none() {
            if change == StoryEdit::Revert {
                return;
            }
            let shown = self
                .shown_script(open.script)
                .and_then(|script| script.section(open.section))
                .map(|(_, file, _)| file.clone());
            match shown {
                Some(from) => {
                    if let Err(error) = draft.file.take_section(&from, open.section) {
                        self.messages.push(Message::Error(error.to_string()));
                        return;
                    }
                }
                None => draft.file.sections.push(Section {
                    id: open.section,
                    body: SectionBody::Function {
                        params: vec!["original".to_owned()],
                        body: vec![edit::end_script()],
                    },
                }),
            }
        }
        let selected = match apply_change(&mut draft.file, &open, &change) {
            Ok(selected) => selected,
            Err(error) => {
                self.messages.push(Message::Error(error));
                return;
            }
        };
        draft.file.drop_unreached_routines();
        draft.file.has_routines = !draft.file.routines.is_empty();
        let after = (draft.file != draft.base).then(|| Box::new(draft));
        if let Some(open) = &mut self.section {
            open.selected = selected;
            if change == StoryEdit::Revert {
                open.routine = None;
            }
        }
        self.record(Edit::Story {
            script: open.script,
            before: before.map(Box::new),
            after,
        });
    }

    pub(crate) fn open_routine(&mut self, routine: Option<String>) {
        if let Some(open) = &mut self.section {
            open.routine = routine;
            open.selected = None;
        }
    }

    pub(crate) fn select_stmt(&mut self, path: Option<StmtPath>) {
        if let Some(open) = &mut self.section {
            open.selected = path;
        }
    }
}

fn apply_change(
    file: &mut StoryFile,
    open: &OpenSection,
    change: &StoryEdit,
) -> Result<Option<StmtPath>, String> {
    if *change == StoryEdit::Revert {
        file.remove_section(open.section);
        return Ok(None);
    }
    let block = match &open.routine {
        Some(name) => file.routine_mut(name).map(|routine| &mut routine.body),
        None => file.section_body_mut(open.section),
    }
    .ok_or_else(|| text::no_code().to_owned())?;
    let selected = match change {
        StoryEdit::Insert { at, stmt } => edit::insert(block, at, stmt.clone()).then(|| at.clone()),
        StoryEdit::Replace { at, stmt } => {
            edit::replace(block, at, stmt.clone()).then(|| at.clone())
        }
        StoryEdit::Remove(at) => edit::remove(block, at).map(|_| None).unwrap_or(None),
        StoryEdit::Move { at, later } => edit::move_stmt(block, at, *later),
        StoryEdit::SetCondition { at, arm, condition } => {
            edit::set_condition(block, at, *arm, condition.clone()).then(|| at.clone())
        }
        StoryEdit::SetCode(code) => {
            *block = dwe_story::parse::parse_chunk(code).map_err(|error| error.to_string())?;
            None
        }
        StoryEdit::Revert => None,
    };
    Ok(selected)
}
