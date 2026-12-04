use super::*;
use crate::patch::tests::{Packs, fixture_map};

const ENTRY: &str = "  filename: \"TESTA01\"\n  images_8bpp: 1\n  images_4bpp: 0\n  \
                     flags: 140\n  sound_id: 12\n  fixed_time_of_day: false\n  \
                     has_npcs: false\n  doors: null\n  toilet: 3\n  loading_name: 1\n";

/// A base with one map (its day background) and a mod pack the edits go to.
fn content() -> (Packs, Vfs) {
    let packs = Packs::new();
    packs.pack("base", "base", 0);
    packs.file("base/map/testa01/data.yaml", &fixture_map("null"));
    packs.file("base/map/testa01/background_day.png", "png");
    packs.file("base/map/testa01/texture8/000.png", "png");
    packs.file(
        "base/data/maps.yaml",
        &format!(
            "maps:\n- id: \"testa01\"\n  index: 0\n{ENTRY}map_names:\n- \"place a\"\n- \"place b\"\n"
        ),
    );
    packs.pack("my_mod", "mods", 0);
    let vfs = mount(&packs);
    (packs, vfs)
}

fn mount(packs: &Packs) -> Vfs {
    let location = |id: &str, origin| dwe_pack::PackLocation {
        root: packs.dir.path().join(id),
        origin,
    };
    Vfs::mount(&[
        location("base", dwe_pack::PackOrigin::Engine),
        location("my_mod", dwe_pack::PackOrigin::Mod),
    ])
    .unwrap()
}

fn table(vfs: &Vfs) -> MapTable {
    crate::load_map_table(vfs).unwrap()
}

fn target(vfs: &Vfs) -> &MountedPack {
    vfs.packs()
        .iter()
        .find(|pack| pack.id() == "my_mod")
        .unwrap()
}

fn new_copy(name: &str, copy_images: bool) -> NewMap {
    NewMap {
        name: name.to_owned(),
        title: "Prado".to_owned(),
        loading_name: 1,
        connect: None,
        template: Template::Copy {
            from: "testa01".to_owned(),
            copy_images,
            keep_exits: false,
        },
    }
}

fn create(packs: &Packs, new: &NewMap) -> Vfs {
    let vfs = mount(packs);
    let plan = plan_new_map(
        &vfs,
        &table(&vfs),
        &TriggerBands::default(),
        target(&vfs),
        new,
    )
    .unwrap();
    apply_ops(&plan.ops).unwrap();
    mount(packs)
}

#[test]
fn a_copy_takes_the_template_its_images_by_reference_and_frees_its_exits() {
    let (packs, _) = content();
    let vfs = create(&packs, &new_copy("meadow", false));
    let table = table(&vfs);
    let entry = table.find("my_mod:meadow").unwrap();
    assert!(!entry.original_index);
    assert_eq!(entry.loading_name, 1);
    assert_eq!(entry.toilet, Some(3));
    let map = load_map(&vfs, "my_mod:meadow").unwrap();
    assert_eq!(map.assets_map(), "testa01");
    assert_eq!(map.warp(0).unwrap().target_map_id, None);
    assert_eq!(map.warp(0).unwrap().target_map, -1);
    // The exit's trigger is gone; the step trigger stays.
    assert_eq!(map.collision.value(Cell::new(10, 20)), FREE);
    assert_eq!(map.collision.value(Cell::new(11, 20)), 51);
    assert_eq!(crate::backgrounds(&vfs, map.assets_map()).len(), 1);
    let es = std::fs::read_to_string(packs.dir.path().join("my_mod/text/es/my_mod.yaml"));
    assert_eq!(es.unwrap(), "map_names.meadow: Prado\n");
    assert!(packs.dir.path().join("my_mod/text/en/my_mod.yaml").exists());
    // The table the pack writes has no index: the engine numbers a pack's maps.
    let own = std::fs::read_to_string(packs.dir.path().join("my_mod/data/maps.yaml")).unwrap();
    assert!(!own.contains("index"));
    assert_eq!(own_maps(target(&vfs)), ["my_mod:meadow"]);
}

#[test]
fn a_copy_may_take_its_own_images() {
    let (packs, _) = content();
    let vfs = create(&packs, &new_copy("meadow", true));
    let map = load_map(&vfs, "my_mod:meadow").unwrap();
    assert_eq!(map.assets_map(), "my_mod:meadow");
    let folder = packs.dir.path().join("my_mod/map/my_mod/meadow");
    assert!(folder.join("background_day.png").exists());
    assert!(folder.join("texture8/000.png").exists());
}

#[test]
fn names_ids_and_areas_are_checked() {
    let (packs, vfs) = content();
    let table = table(&vfs);
    let plan =
        |new: &NewMap| plan_new_map(&vfs, &table, &TriggerBands::default(), target(&vfs), new);
    assert!(plan(&new_copy("Bad-Name", false)).is_err());
    let mut far = new_copy("meadow", false);
    far.loading_name = 9;
    assert!(plan(&far).is_err());
    let mut untitled = new_copy("meadow", false);
    untitled.title = " ".to_owned();
    assert!(plan(&untitled).is_err());
    let vfs = create(&packs, &new_copy("meadow", false));
    let error = plan_new_map(
        &vfs,
        &self::table(&vfs),
        &TriggerBands::default(),
        target(&vfs),
        &new_copy("meadow", false),
    )
    .unwrap_err();
    assert!(error.to_string().contains("already exists"));
}

#[test]
fn a_blank_map_has_a_generated_background_and_walls_out_of_sight() {
    let (packs, _) = content();
    let new = NewMap {
        name: "field".to_owned(),
        title: "Campo".to_owned(),
        loading_name: 0,
        template: Template::Blank {
            width: 2,
            height: 2,
            image: None,
        },
        connect: Some(Connection {
            map: "testa01".to_owned(),
            exit: 0,
            own_exit: 3,
        }),
    };
    let vfs = create(&packs, &new);
    let map = load_map(&vfs, "my_mod:field").unwrap();
    assert_eq!((map.tiles.width, map.tiles.height), (2, 2));
    assert!(map.npcs.is_empty());
    // Exit 3 leads to the base's map, through two trigger cells; the arrival is on free ground.
    let exit = &map.warps[3];
    assert_eq!(exit.target_map_id.as_deref(), Some("testa01"));
    assert_eq!((exit.target_map, exit.target_exit), (0, 0));
    assert!(
        map.warps
            .iter()
            .filter(|warp| warp.exit != 3)
            .all(|warp| warp.target_map == -1)
    );
    let doors = map
        .collision
        .cells()
        .filter(|&(_, value)| value == 113)
        .count();
    assert_eq!(doors, 2);
    let arrival = world::cell_at(world::to_world(exit.spawn.into()));
    assert_eq!(map.collision.value(arrival), FREE);
    assert_eq!(map.assets_map(), "my_mod:field");
    let walls = map
        .collision
        .cells()
        .filter(|&(_, value)| value == BLOCKED_BIT)
        .count();
    assert!(walls > 0 && walls < 10_000);
    let png = std::fs::read(
        packs
            .dir
            .path()
            .join("my_mod/map/my_mod/field/background_day.png"),
    );
    let decoder = png::Decoder::new(Cursor::new(png.unwrap()));
    let info = decoder.read_info().unwrap().info().clone();
    assert_eq!((info.width, info.height), (256, 256));
    assert_eq!(info.color_type, png::ColorType::Indexed);
    let entry = self::table(&vfs).find("my_mod:field").cloned().unwrap();
    assert!(entry.fixed_time_of_day);
}

#[test]
fn a_users_background_must_be_whole_tiles_and_becomes_indexed() {
    let folder = tempfile::tempdir().unwrap();
    let file = folder.path().join("bg.png");
    let write = |width: u32, height: u32| {
        let mut out = Vec::new();
        let mut encoder = png::Encoder::new(&mut out, width, height);
        encoder.set_color(png::ColorType::Rgb);
        encoder.set_depth(png::BitDepth::Eight);
        let mut writer = encoder.write_header().unwrap();
        let pixels: Vec<u8> = (0..width * height)
            .flat_map(|i| [(i % 3) as u8 * 50, 10, 20])
            .collect();
        writer.write_image_data(&pixels).unwrap();
        drop(writer);
        std::fs::write(&file, out).unwrap();
    };
    write(256, 128);
    let (tiles, png) = user_background(&file).unwrap();
    assert_eq!(tiles, IVec2::new(2, 1));
    let info = png::Decoder::new(Cursor::new(png))
        .read_info()
        .unwrap()
        .info()
        .clone();
    assert_eq!(info.color_type, png::ColorType::Indexed);
    write(200, 128);
    assert!(
        user_background(&file)
            .unwrap_err()
            .to_string()
            .contains("whole tiles")
    );
}

#[test]
fn a_pack_renames_and_deletes_only_its_own_maps() {
    let (packs, _) = content();
    let vfs = create(&packs, &new_copy("meadow", false));
    // An exit of the pack's own patch leads to the map.
    packs.file(
        "my_mod/map/testa01/patch.yaml",
        "warps:\n- exit: 1\n  target_map: -1\n  target_map_id: \"my_mod:meadow\"\n  target_exit: 0\n",
    );
    let vfs = {
        drop(vfs);
        mount(&packs)
    };
    assert!(plan_delete_map(target(&vfs), "testa01").is_err());
    let plan = plan_rename_map(&vfs, &table(&vfs), target(&vfs), "my_mod:meadow", "glade").unwrap();
    apply_ops(&plan.ops).unwrap();
    let vfs = mount(&packs);
    assert!(load_map(&vfs, "my_mod:glade").is_ok());
    assert!(table(&vfs).find("my_mod:meadow").is_none());
    assert_eq!(
        load_map(&vfs, "testa01")
            .unwrap()
            .warp(1)
            .unwrap()
            .target_map_id
            .as_deref(),
        Some("my_mod:glade")
    );
    let es = std::fs::read_to_string(packs.dir.path().join("my_mod/text/es/my_mod.yaml"));
    assert_eq!(es.unwrap(), "map_names.glade: Prado\n");
    assert!(!packs.dir.path().join("my_mod/map/my_mod/meadow").exists());

    let plan = plan_delete_map(target(&vfs), "my_mod:glade").unwrap();
    apply_ops(&plan.ops).unwrap();
    let vfs = mount(&packs);
    assert!(table(&vfs).find("my_mod:glade").is_none());
    assert!(!packs.dir.path().join("my_mod/map/my_mod").exists());
    assert!(own_maps(target(&vfs)).is_empty());
}
