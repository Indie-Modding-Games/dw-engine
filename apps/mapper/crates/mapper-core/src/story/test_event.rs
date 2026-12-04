//! What testing an event in the connected game sets up: the section, its stage and where the player stands.

use super::*;

impl Mapper {
    /// What "Test event" does for an event of the map shown.
    pub fn test_plan(&self, event: &Event) -> TestPlan {
        let mut plan = TestPlan {
            map: self
                .map
                .as_ref()
                .map(|map| map.document.id.clone())
                .unwrap_or_default(),
            ..TestPlan::default()
        };
        if let Some((_, file, block)) = self
            .shown_script(event.script)
            .and_then(|script| script.section(event.section))
        {
            let mut found = conditions(file, block);
            // The section open in the editor with a line chosen: also what reaches that line.
            let open = self
                .section
                .as_ref()
                .filter(|open| open.script == event.script && open.section == event.section);
            if let Some((open, selected)) =
                open.and_then(|open| Some((open, open.selected.as_ref()?)))
            {
                let shown = match &open.routine {
                    Some(name) => file.routine(name).map(|routine| &routine.body),
                    None => Some(block),
                };
                if let Some(shown) = shown {
                    found.extend(path_conditions(shown, selected));
                    plan.to_selected = true;
                }
            }
            // An NPC talks only when the map's entry section spawns it.
            if let EventKind::Talk { slot } = event.kind {
                found.extend(self.spawn_conditions(slot).unwrap_or_default());
            }
            let found = needs(&found);
            plan.writes = found.writes;
            if let Some(content) = &self.content {
                let names = dwe_story::describe::Names {
                    story: &self.story_names,
                    texts: &self.story.texts,
                    maps: &content.table,
                };
                plan.others = found
                    .others
                    .iter()
                    .map(|condition| names.condition(condition))
                    .collect();
            }
        }
        let document = self.map.as_ref().map(|map| &map.document);
        match event.kind {
            EventKind::Step | EventKind::Confirm => {
                plan.place = event.centre_cell().map(|cell| place_on_cell(cell, 0));
                plan.press = event.kind == EventKind::Confirm;
            }
            EventKind::Talk { slot } => {
                plan.place = document
                    .and_then(|document| document.npcs.get(slot))
                    .map(place_by_npc);
                plan.press = true;
            }
            EventKind::MapEntry | EventKind::MapLoaded => {}
        }
        plan
    }
}

/// The `place` operands that put the player in the middle of a cell.
fn place_on_cell(cell: dwe_map::Cell, rotation: i32) -> String {
    crate::live::place_player(dwe_map::world::cell_center(cell), rotation)
}
/// The `place` operands that put the player in front of an NPC (where it faces), facing it.
fn place_by_npc(npc: &Npc) -> String {
    use dwe_map::world;
    let at = world::to_world(npc.position.into());
    let ahead = world::forward_of_yaw(world::yaw_from_original(npc.rotation.y));
    let player = at + ahead * NPC_TALK_DISTANCE;
    crate::live::place_player(player, world::rotation_facing(at - player))
}
/// How far in front of an NPC "Test event" puts the player, in world units.
const NPC_TALK_DISTANCE: f32 = 150.0;
