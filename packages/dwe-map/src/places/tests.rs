use super::*;
use crate::document::RawVec3;
use crate::patch::tests::Packs;

const TABLE: &str = "maps:\n\
    - {id: area_a, index: 0, filename: AREA_A, images_8bpp: 1, images_4bpp: 0, flags: 128, sound_id: 0, fixed_time_of_day: false, has_npcs: true, doors: 0, toilet: 0, loading_name: 0}\n\
    - {id: area_b, index: 1, filename: AREA_B, images_8bpp: 1, images_4bpp: 0, flags: 128, sound_id: 0, fixed_time_of_day: false, has_npcs: true, doors: 0, toilet: null, loading_name: 0}\n\
    - {id: area_c, index: 2, filename: AREA_C, images_8bpp: 1, images_4bpp: 0, flags: 128, sound_id: 0, fixed_time_of_day: false, has_npcs: true, doors: null, toilet: null, loading_name: 0}\n\
    doors:\n- index: 0\n  doors:\n  - {model_id: 9, position: {x: 1, y: 0, z: 2}, rotation: 0}\n\
    toilets:\n- {index: 0, x1: 10, z1: 20, x2: 30, z2: 40}\n\
    map_names: [one]\nlight_updates: []\n";

fn stack() -> Packs {
    let packs = Packs::new();
    packs.pack("base", "base", 0);
    packs.file("base/data/maps.yaml", TABLE);
    packs.pack("mine", "mods", 0);
    packs
}

fn table(packs: &Packs) -> MapTable {
    crate::load_map_table(&packs.mount(&["base", "mine"])).unwrap()
}

fn save(packs: &Packs, map: &str, change: impl Fn(&mut Places)) -> MapTable {
    let vfs = packs.mount(&["base", "mine"]);
    let table = crate::load_map_table(&vfs).unwrap();
    let before = Places::of(&table, table.find(map));
    let mut after = before.clone();
    change(&mut after);
    let target = vfs.packs().iter().find(|pack| pack.id() == "mine").unwrap();
    let change = plan_places_save(&vfs, target, map, &before, &after)
        .unwrap()
        .unwrap();
    crate::save::write_changes(&[change]).unwrap();
    let table = self::table(packs);
    assert_eq!(Places::of(&table, table.find(map)).doors, after.doors);
    table
}

#[test]
fn a_shared_set_gets_a_copy_and_an_own_set_is_changed() {
    let packs = stack();
    let table = save(&packs, "area_a", |places| {
        places.doors = places.door_slots();
        places.doors[1].model_id = Some(4);
        places.doors[1].position = RawVec3 { x: 5, y: 0, z: 6 };
    });
    // area_a shared set 0 with area_b: it now has set 1, and area_b keeps set 0.
    assert_eq!(table.find("area_a").unwrap().doors, Some(1));
    assert_eq!(table.find("area_b").unwrap().doors, Some(0));
    assert_eq!(
        table
            .doors_of(table.find("area_b").unwrap())
            .unwrap()
            .doors
            .len(),
        1
    );
    // A second save changes area_a's own set in place.
    let table = save(&packs, "area_a", |places| places.doors[1].rotation = 1024);
    assert_eq!(table.doors.len(), 2);
    assert_eq!(table.find("area_a").unwrap().doors, Some(1));
}

#[test]
fn toilets_are_moved_added_and_removed() {
    let packs = stack();
    let table = save(&packs, "area_a", |places| {
        places.toilet.as_mut().unwrap().x1 = 99;
    });
    assert_eq!(
        table.toilet_of(table.find("area_a").unwrap()).unwrap().x1,
        99
    );
    assert_eq!(table.toilets.len(), 1);
    let table = save(&packs, "area_c", |places| {
        places.toilet = Some(MapToilet {
            index: 0,
            x1: 1,
            z1: 2,
            x2: 3,
            z2: 4,
        });
    });
    let c = table.find("area_c").unwrap();
    assert_eq!(c.toilet, Some(1));
    assert_eq!(table.toilet_of(c).unwrap().z2, 4);
    let table = save(&packs, "area_a", |places| places.toilet = None);
    assert_eq!(table.find("area_a").unwrap().toilet, None);
}
