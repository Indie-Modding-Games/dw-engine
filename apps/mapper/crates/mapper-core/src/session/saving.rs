//! Saving the map shown, with its story drafts and places, into the target pack.

use dwe_map::save::{FileChange, SavePlan};
use dwe_pack::MountedPack;
use dwe_story::save::StorySavePlan;

use super::*;

impl Mapper {
    /// Saves the map shown into the target pack, with its story drafts, lines, doors and toilet;
    /// true when it was written.
    pub fn save(&mut self, mode: SaveMode) -> bool {
        self.save_problems.clear();
        self.story_problems.clear();
        let Some(target) = self.current_target() else {
            self.messages
                .push(Message::Error(crate::text::no_target().to_owned()));
            return false;
        };
        let Some(planned) = self.plan_target_save(&target, mode) else {
            return false;
        };
        if planned.map.has_errors() || self.story_problems.iter().any(StoryProblem::is_error) {
            self.messages
                .push(Message::Error(crate::text::save_refused().to_owned()));
            return false;
        }
        let story_saved = !planned.story.changes.is_empty() || planned.places.is_some();
        let warps_changed = !planned.story.warps_changed.is_empty();
        let mut changes = planned.map.changes;
        changes.extend(planned.story.changes);
        changes.extend(planned.places);
        if let Err(error) = write_changes(&changes) {
            self.messages.push(Message::Error(format!(
                "{}: {error}",
                crate::text::save_failed()
            )));
            return false;
        }
        self.mark_saved(story_saved);
        self.report_saved(&target, &changes);
        if warps_changed {
            self.make_script_warps(&target.root);
        }
        true
    }

    /// The map, story and places plans for the target pack, with their problems kept; none when
    /// no content, map or pack is there.
    fn plan_target_save(&mut self, target: &SaveTarget, mode: SaveMode) -> Option<PlannedSave> {
        let (Some(content), Some(map)) = (&self.content, &mut self.map) else {
            return None;
        };
        map.history.end_group();
        let pack = content
            .vfs()
            .packs()
            .iter()
            .find(|pack| pack.root == target.root)?;
        let mode = save_mode_for(mode, map, pack, &mut self.messages);
        let plan = plan_save(
            content.vfs(),
            &content.table,
            &self.bands,
            pack,
            &map.loaded,
            &map.document,
            mode,
        );
        let story = plan_story_save(
            content.vfs(),
            &self.story.patches,
            pack,
            &map.drafts.scripts,
            &map.drafts.texts,
            dwe_story::texts::ENGLISH,
        );
        let places = match &map.drafts.places {
            Some(after) => {
                plan_places_save(content.vfs(), pack, &map.document.id, &map.places, after)
            }
            None => Ok(None),
        };
        self.save_problems = plan.problems.clone();
        self.story_problems = story.problems.clone();
        let places = places.unwrap_or_else(|error| {
            self.story_problems
                .push(StoryProblem::Error(error.to_string()));
            None
        });
        Some(PlannedSave {
            map: plan,
            story,
            places,
        })
    }

    fn mark_saved(&mut self, story_saved: bool) {
        if let Some(map) = &mut self.map {
            map.history.mark_clean();
            if story_saved {
                // The drafts are the packs' files now; their undo steps would not undo the files.
                map.drafts = Drafts::default();
                map.history = History::default();
            }
        }
        self.saves += 1;
    }

    fn report_saved(&mut self, target: &SaveTarget, changes: &[FileChange]) {
        let files: Vec<String> = changes
            .iter()
            .map(|change| change.path.display().to_string())
            .collect();
        let written = if files.is_empty() {
            crate::text::nothing_to_save().to_owned()
        } else {
            files.join(", ")
        };
        self.reload_content(true);
        self.messages.push(Message::Info(format!(
            "{} {}: {written}",
            crate::text::saved_in(),
            target.id
        )));
        for problem in &self.story_problems {
            if let StoryProblem::Warning(warning) = problem {
                self.messages.push(Message::Info(warning.clone()));
            }
        }
    }

    /// The dwx command that makes the target's `field/script_warps` again from the packs' Lua.
    pub fn script_warps_command(&self, target: &std::path::Path) -> Option<Vec<String>> {
        let content = self.content.as_ref()?;
        let folders = &content.folders;
        let dwx = self
            .settings
            .dwx
            .clone()
            .unwrap_or_else(|| PathBuf::from("dwx"));
        let mut command = vec![
            dwx.display().to_string(),
            "script-warps".to_owned(),
            folders.content.display().to_string(),
        ];
        for folder in folders.team_packs.iter().chain(&folders.mods) {
            command.push("--with".to_owned());
            command.push(folder.display().to_string());
        }
        command.push("-o".to_owned());
        command.push(target.join("field/script_warps.yaml").display().to_string());
        Some(command)
    }

    /// Runs dwx to make `field/script_warps` again (when it is set), or says the command.
    fn make_script_warps(&mut self, target: &std::path::Path) {
        let Some(command) = self.script_warps_command(target) else {
            return;
        };
        let line = command.join(" ");
        if self.settings.dwx.is_none() {
            self.messages.push(Message::Error(format!(
                "{}: {line}",
                crate::text::warps_by_hand()
            )));
            return;
        }
        let ran = std::process::Command::new(&command[0])
            .args(&command[1..])
            .output();
        match ran {
            Ok(output) if output.status.success() => {
                self.messages.push(Message::Info(format!(
                    "{}: {}",
                    crate::text::warps_made(),
                    command.last().map_or("", String::as_str)
                )));
                self.reload_content(true);
            }
            Ok(output) => self.messages.push(Message::Error(format!(
                "{} ({line}): {}",
                crate::text::warps_failed(),
                String::from_utf8_lossy(&output.stderr).trim()
            ))),
            Err(error) => self.messages.push(Message::Error(format!(
                "{} ({line}): {error}",
                crate::text::warps_failed()
            ))),
        }
    }
}

/// What a save writes: the map's plan, the story's and the places'.
struct PlannedSave {
    map: SavePlan,
    story: StorySavePlan,
    places: Option<FileChange>,
}

/// Patches name NPC slots by place: a list that grew or shrank goes as the whole data. A map the
/// target added itself is its own data: edit that, not a patch beside it.
fn save_mode_for(
    mode: SaveMode,
    map: &OpenMap,
    pack: &MountedPack,
    messages: &mut Vec<Message>,
) -> SaveMode {
    if mode != SaveMode::Patch {
        return mode;
    }
    if npc_count_changed(&map.loaded, &map.document) {
        messages.push(Message::Info(crate::text::npcs_save_whole().to_owned()));
        return SaveMode::WholeData;
    }
    if dwe_map::new_map::own_maps(pack).contains(&map.document.id) {
        return SaveMode::WholeData;
    }
    mode
}
