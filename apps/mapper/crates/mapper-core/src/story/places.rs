//! The doors and the toilet of the map shown.

use super::*;

impl Mapper {
    /// The doors and the toilet of the map shown, as edited.
    pub fn places(&self) -> Places {
        self.map.as_ref().map_or_else(Places::default, |map| {
            map.drafts
                .places
                .clone()
                .unwrap_or_else(|| map.places.clone())
        })
    }
    pub(crate) fn set_places(&mut self, places: Places) {
        let Some(map) = &self.map else { return };
        let before = map.drafts.places.clone().map(Box::new);
        let after = (places != map.places).then(|| Box::new(places));
        self.record(Edit::Places { before, after });
    }
    pub(crate) fn set_door(&mut self, slot: usize, door: MapDoor) {
        let mut places = self.places();
        let mut doors = places.door_slots();
        let Some(known) = doors.get_mut(slot) else {
            return;
        };
        *known = door;
        places.doors = doors;
        self.set_places(places);
    }
    pub(crate) fn set_toilet(&mut self, toilet: Option<MapToilet>) {
        let mut places = self.places();
        places.toilet = toilet.map(|toilet| MapToilet {
            index: places.toilet.as_ref().map_or(0, |known| known.index),
            ..toilet
        });
        self.set_places(places);
    }
}
