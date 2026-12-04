//! Opening maps and moving between them: by id, by exit, back and to the next map.

use super::*;

impl Mapper {
    /// Whether an action only opens the map already shown again (nothing is lost).
    pub(super) fn reopens_shown_map(&self, action: &Action) -> bool {
        let shown = self.map.as_ref().map(|map| map.document.id.as_str());
        matches!(action, Action::OpenMap(id) if Some(id.as_str()) == shown)
    }
    /// Answers the question about unsaved changes and runs the action that waited, unless the
    /// save failed or the answer was to stay.
    pub(super) fn resolve(&mut self, choice: PendingChoice) {
        let Some(action) = self.pending.take() else {
            return;
        };
        match choice {
            PendingChoice::Cancel => return,
            PendingChoice::Save => {
                if !self.save(SaveMode::Patch) {
                    return;
                }
            }
            PendingChoice::Discard => {
                if let Some(map) = &mut self.map {
                    map.history.mark_clean();
                }
            }
        }
        self.apply(*action);
    }
    /// Opens a map, remembering the one shown for Back.
    fn open_map(&mut self, id: &str) -> bool {
        let previous = self.map.as_ref().map(|map| map.document.id.clone());
        if !self.load_map(id) {
            return false;
        }
        if let Some(previous) = previous.filter(|previous| previous != id) {
            self.history.push(previous);
        }
        true
    }
    pub(super) fn load_map(&mut self, id: &str) -> bool {
        let Some(content) = &self.content else {
            return false;
        };
        let document = match dwe_map::load_map(content.vfs(), id) {
            Ok(document) => document,
            Err(error) => {
                self.messages.push(Message::Error(error.to_string()));
                return false;
            }
        };
        let entry = content.table.find(id).cloned();
        let camera = MapCamera::new(document.camera_desc());
        let places = Places::of(&content.table, entry.as_ref());
        let overlay = MapOverlay::build(&document, &places, &content.table, &camera, &self.bands);
        let backgrounds = dwe_map::backgrounds(content.vfs(), document.assets_map());
        self.map = Some(OpenMap {
            loaded: document.clone(),
            document,
            history: History::default(),
            entry,
            camera,
            overlay,
            backgrounds,
            drafts: Drafts::default(),
            places,
            events: MapEvents::default(),
            scripts: BTreeMap::new(),
        });
        self.hover = None;
        self.selection = None;
        self.drag = None;
        self.revision += 1;
        self.refresh_story();
        true
    }
    pub(super) fn fit(&mut self) {
        if let Some(map) = &self.map {
            self.view.fit(map.background_size());
        }
    }
    /// Centres the view on where the player arrives through an exit, at a readable zoom.
    fn focus_exit(&mut self, exit: i32) {
        self.fit();
        let Some(map) = &self.map else { return };
        let arrival = map
            .overlay
            .exits
            .iter()
            .find(|mark| mark.exit == exit)
            .and_then(|mark| mark.arrival);
        if let Some(arrival) = arrival {
            self.view.center = arrival.from;
            self.view.zoom = self.view.zoom.max(1.0);
        }
    }
    pub(super) fn follow_exit(&mut self, exit: i32) {
        let destination = self.map.as_ref().and_then(|map| {
            let mark = map.overlay.exits.iter().find(|mark| mark.exit == exit)?;
            let (id, exit) = mark.target.destination()?;
            Some((id.to_owned(), exit))
        });
        if let Some((map, exit)) = destination {
            self.apply(Action::OpenMapAtExit { map, exit });
        }
    }
    /// Opens the map before or after the one shown in the browser's list.
    pub(super) fn open_adjacent_map(&mut self, later: bool) {
        let ids: Vec<String> = self
            .groups()
            .into_iter()
            .flat_map(|group| group.maps)
            .map(|map| map.id)
            .collect();
        if ids.is_empty() {
            return;
        }
        let shown = self.map.as_ref().map(|map| map.document.id.as_str());
        let next = match shown.and_then(|shown| ids.iter().position(|id| id == shown)) {
            Some(at) if later => (at + 1) % ids.len(),
            Some(at) => (at + ids.len() - 1) % ids.len(),
            None => 0,
        };
        let id = ids[next].clone();
        if self.open_map(&id) {
            self.fit();
        }
    }

    pub(super) fn open_map_fitted(&mut self, id: &str) {
        if self.open_map(id) {
            self.fit();
        }
    }

    pub(super) fn open_map_at_exit(&mut self, map: &str, exit: i32) {
        if self.open_map(map) {
            self.focus_exit(exit);
        }
    }

    pub(super) fn back(&mut self) {
        if let Some(previous) = self.history.pop()
            && self.load_map(&previous)
        {
            self.fit();
        }
    }

    pub(super) fn click(&mut self, position: Vec2) {
        if let Some(exit) = self.exit_under(position) {
            self.follow_exit(exit);
        }
    }

    pub(super) fn revert(&mut self) {
        if let Some(id) = self.map.as_ref().map(|map| map.document.id.clone()) {
            let view = self.view;
            self.load_map(&id);
            self.view = view;
        }
    }
}
