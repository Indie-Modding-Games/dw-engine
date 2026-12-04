//! The dialogue lines of the map's story.

use super::*;

impl Mapper {
    /// A dialogue line as edited, or as the packs have it.
    pub fn text_of(&self, key: &str) -> Option<&str> {
        self.map
            .as_ref()
            .and_then(|map| map.drafts.texts.get(key))
            .map(String::as_str)
            .or_else(|| self.story.texts.text(key))
    }
    /// Sets a dialogue line (in every place its key is shown).
    pub(crate) fn set_text(&mut self, key: &str, line: &str) {
        let Some(map) = &self.map else { return };
        let before = map.drafts.texts.get(key).cloned();
        let after = (self.story.texts.text(key) != Some(line)).then(|| line.to_owned());
        self.record(Edit::Text {
            key: key.to_owned(),
            before,
            after,
        });
    }
    /// A key of a script's table that no line has yet.
    pub fn free_text_key(&self, script: u16) -> String {
        let table = text_table(script);
        let mut keys = self.story.texts.keys(&table);
        if let Some(map) = &self.map {
            keys.extend(map.drafts.texts.keys().cloned());
        }
        let next = keys
            .iter()
            .filter_map(|key| split_key(key).filter(|(owner, _)| *owner == table))
            .filter_map(|(_, inner)| inner.strip_prefix("text."))
            .filter_map(|id| u32::from_str_radix(id, 16).ok())
            .max()
            .map_or(0, |max| max + 1);
        format!("{table}.text.{next:04x}")
    }
}
