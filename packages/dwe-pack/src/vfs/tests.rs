use super::*;

fn write_pack(root: &Path, folder: &str, manifest: &str, files: &[&str]) -> PackLocation {
    let pack = root.join(folder);
    std::fs::create_dir_all(&pack).unwrap();
    std::fs::write(pack.join("pack.yaml"), manifest).unwrap();
    for file in files {
        let path = pack.join(file);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, folder).unwrap();
    }
    PackLocation {
        root: pack,
        origin: PackOrigin::Engine,
    }
}

fn ids_of(vfs: &Vfs) -> Vec<&str> {
    vfs.packs().iter().map(MountedPack::id).collect()
}

#[test]
fn stacks_by_layer_priority_dependencies_and_id() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let locations = vec![
        write_pack(root, "m2", "id: mod_b\nversion: 1.0.0\nlayer: mods\n", &[]),
        write_pack(
            root,
            "m1",
            "id: mod_a\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: mod_b\n    min_version: 1.0.0\n",
            &[],
        ),
        write_pack(
            root,
            "hi",
            "id: high\nversion: 1.0.0\nlayer: mods\npriority: 5\n",
            &[],
        ),
        write_pack(root, "b", "id: base\nversion: 1.0.0\nlayer: base\n", &[]),
        write_pack(
            root,
            "g",
            "id: game\nversion: 1.0.0\nlayer: base\npriority: 1\n",
            &[],
        ),
        write_pack(
            root,
            "u",
            "id: user_pack\nversion: 1.0.0\nlayer: user\n",
            &[],
        ),
    ];
    let vfs = Vfs::mount(&locations).unwrap();
    // mod_a depends on mod_b, so it goes above it despite its id.
    assert_eq!(
        ids_of(&vfs),
        vec!["base", "game", "mod_b", "mod_a", "high", "user_pack"]
    );
}

#[test]
fn the_highest_pack_wins_whatever_the_extension() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let locations = vec![
        write_pack(
            root,
            "hd",
            "id: hd\nversion: 1.0.0\nlayer: remaster\n",
            &["map/area_a/background_day.ktx2"],
        ),
        write_pack(
            root,
            "base",
            "id: base\nversion: 1.0.0\nlayer: base\n",
            &[
                "map/area_a/background_day.png",
                "map/area_a/data.yaml",
                ".git/x",
            ],
        ),
    ];
    let vfs = Vfs::mount(&locations).unwrap();
    let background = AssetId::parse("map/area_a/background_day").unwrap();
    let (pack, file) = vfs.resolve(&background).unwrap();
    assert_eq!(pack.id(), "hd");
    assert!(file.ends_with("background_day.ktx2"));
    assert_eq!(vfs.read_text(&background).unwrap(), "hd");
    assert_eq!(vfs.sources(&background).len(), 2);
    assert_eq!(vfs.overridden_ids(), vec![&background]);
    assert_eq!(vfs.ids().count(), 2);
    assert_eq!(
        vfs.ids_with_prefix("map/area_a/").count(),
        2,
        "both files of the map"
    );
}

#[test]
fn refuses_twice_mounted_missing_and_cyclic_dependencies() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let a = write_pack(root, "a", "id: same\nversion: 1.0.0\nlayer: base\n", &[]);
    let b = write_pack(root, "b", "id: same\nversion: 1.0.0\nlayer: base\n", &[]);
    assert!(Vfs::mount(&[a, b]).is_err());

    let missing = write_pack(
        root,
        "c",
        "id: c\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: nowhere\n    min_version: 1.0.0\n",
        &[],
    );
    assert!(Vfs::mount(&[missing]).is_err());

    let old = write_pack(root, "d", "id: d\nversion: 1.0.0\nlayer: base\n", &[]);
    let wants_new = write_pack(
        root,
        "e",
        "id: e\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: d\n    min_version: 2.0.0\n",
        &[],
    );
    assert!(Vfs::mount(&[old.clone(), wants_new]).is_err());

    let higher = write_pack(root, "f", "id: f\nversion: 1.0.0\nlayer: mods\n", &[]);
    let base_needs_mod = write_pack(
        root,
        "g",
        "id: g\nversion: 1.0.0\nlayer: base\ndependencies:\n  - id: f\n    min_version: 1.0.0\n",
        &[],
    );
    assert!(Vfs::mount(&[higher, base_needs_mod]).is_err());

    let x = write_pack(
        root,
        "x",
        "id: x\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: y\n    min_version: 1.0.0\n",
        &[],
    );
    let y = write_pack(
        root,
        "y",
        "id: y\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: x\n    min_version: 1.0.0\n",
        &[],
    );
    let error = Vfs::mount(&[x, y]).unwrap_err().to_string();
    assert!(error.contains("cycle"), "{error}");
}

#[test]
fn refuses_files_without_a_valid_id() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let bad = write_pack(
        root,
        "a",
        "id: a\nversion: 1.0.0\nlayer: base\n",
        &["map/Area/data.yaml"],
    );
    assert!(Vfs::mount(&[bad]).is_err());
    let twice = write_pack(
        root,
        "b",
        "id: b\nversion: 1.0.0\nlayer: base\n",
        &["model.gltf", "model.glb"],
    );
    assert!(Vfs::mount(&[twice]).is_err());
}
