//! The mounted content: opening and reloading it, its save targets and the settings kept for it.

use super::*;

impl Mapper {
    /// The packs saves may go to.
    pub fn targets(&self) -> Vec<SaveTarget> {
        self.content
            .as_ref()
            .map(writable_targets)
            .unwrap_or_default()
    }
    /// The target pack, when it is one of the packs saves may go to.
    pub fn current_target(&self) -> Option<SaveTarget> {
        let root = self.target.as_ref()?;
        self.targets()
            .into_iter()
            .find(|target| &target.root == root)
    }
    /// The browser's groups for the current filter.
    pub fn groups(&self) -> Vec<MapGroup> {
        let Some(content) = &self.content else {
            return Vec::new();
        };
        group_maps(
            &content.table,
            |id| content.has_map(id),
            self.group_by,
            &self.filter,
        )
    }
    /// The file of the background shown: the chosen variant, or the map's first.
    pub fn background_file(&self) -> Option<PathBuf> {
        let content = self.content.as_ref()?;
        let map = self.map.as_ref()?;
        let background = map
            .backgrounds
            .iter()
            .find(|background| background.variant == self.variant)
            .or_else(|| map.backgrounds.first())?;
        content
            .vfs()
            .resolve(&background.id)
            .map(|(_, file)| file.to_path_buf())
    }
    pub(super) fn open_content(&mut self, folders: GameFolders) {
        match Content::mount(folders) {
            Ok(content) => {
                for skipped in &content.game.skipped_mods {
                    self.messages.push(Message::Error(format!(
                        "{}: {} ({})",
                        crate::text::skipped_mod(),
                        skipped.path.display(),
                        skipped.reason
                    )));
                }
                if !content.game.archives.is_empty() {
                    self.messages.push(Message::Info(format!(
                        "{}: {}",
                        crate::text::archives_not_read(),
                        content.game.archives.len()
                    )));
                }
                self.bands = TriggerBands::load(content.vfs()).unwrap_or_else(|error| {
                    self.messages.push(Message::Error(format!(
                        "{error} ({})",
                        crate::text::default_bands()
                    )));
                    TriggerBands::default()
                });
                self.story_names = StoryNames::load(content.vfs()).unwrap_or_else(|error| {
                    self.messages.push(Message::Error(error.to_string()));
                    StoryNames::default()
                });
                self.story = StoryContent::load(content.vfs());
                for problem in &self.story.patches.problems {
                    self.messages.push(Message::Error(problem.clone()));
                }
                self.section = None;
                self.content = Some(content);
                self.world.invalidate();
                self.map = None;
                self.history.clear();
                self.hover = None;
                self.selection = None;
                self.drag = None;
                self.revision += 1;
                if self.current_target().is_none() {
                    self.target = self.settings.last_target.clone();
                    if self.current_target().is_none() {
                        self.target = None;
                    }
                }
            }
            Err(error) => self.messages.push(Message::Error(error)),
        }
    }
    /// Mounts the content again and opens the map shown again at the same view. With
    /// `keep_edits` the document and its history stay (after a save, whose files the new mount
    /// reads); without, the map is read again from the packs.
    pub(crate) fn reload_content(&mut self, keep_edits: bool) {
        let Some(folders) = self.content.as_ref().map(|content| content.folders.clone()) else {
            return;
        };
        let shown = self.map.take();
        let (view, history, selection) = (self.view, self.history.clone(), self.selection);
        let section = self.section.clone();
        self.open_content(folders);
        self.section = section;
        let Some(shown) = shown else { return };
        if !self.load_map(&shown.document.id) {
            return;
        }
        self.view = view;
        self.history = history;
        if let Some(map) = &mut self.map
            && keep_edits
        {
            map.document = shown.document;
            map.history = shown.history;
            map.drafts = shown.drafts;
            self.selection = selection;
        }
        self.refresh_overlay();
        self.refresh_story();
    }
    /// Builds the layers again after the document changed.
    pub(super) fn refresh_overlay(&mut self) {
        let places = self.places();
        let (Some(content), Some(map)) = (&self.content, &mut self.map) else {
            return;
        };
        map.overlay = MapOverlay::build(
            &map.document,
            &places,
            &content.table,
            &map.camera,
            &self.bands,
        );
    }
    pub(super) fn set_target(&mut self, root: Option<PathBuf>) {
        self.target = root;
        if self.target.is_some() {
            self.settings.last_target = self.target.clone();
            self.store_settings();
        }
    }
    pub(crate) fn store_settings(&mut self) {
        if let Some(file) = &self.settings_file
            && let Err(error) = self.settings.store(file)
        {
            self.messages
                .push(Message::Error(format!("{}: {error}", file.display())));
        }
    }
    pub(super) fn create_mod_pack(&mut self, folder: &std::path::Path, id: &str) {
        let root = match create_mod_pack(folder, id) {
            Ok(root) => root,
            Err(error) => {
                self.messages.push(Message::Error(error));
                return;
            }
        };
        if let Some(content) = &mut self.content {
            let mods = &mut content.folders.mods;
            if !mods.iter().any(|known| known == folder) {
                mods.push(folder.to_path_buf());
            }
        }
        self.reload_content(true);
        self.set_target(Some(root.clone()));
        if self.current_target().is_none() {
            self.messages.push(Message::Error(format!(
                "{}: {}",
                crate::text::pack_not_mounted(),
                root.display()
            )));
        }
    }

    pub(super) fn set_dwx_path(&mut self, path: Option<PathBuf>) {
        self.settings.dwx = path;
        self.store_settings();
    }

    pub(super) fn set_reload_on_save(&mut self, on: bool) {
        self.settings.reload_on_save = Some(on);
        self.store_settings();
    }
}
