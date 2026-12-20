use super::*;

fn pack(root: &Path, folder: &str, manifest: &str) -> PathBuf {
    let path = root.join(folder);
    std::fs::create_dir_all(&path).unwrap();
    std::fs::write(path.join("pack.yaml"), manifest).unwrap();
    path
}

#[test]
fn mounts_content_its_packs_the_team_packs_and_good_mods() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    pack(
        root,
        "content/base",
        "id: base\nversion: 1.0.0\nlayer: base\n",
    );
    pack(
        root,
        "content/packs/extra",
        "id: extra\nversion: 1.0.0\nlayer: remaster\n",
    );
    pack(
        root,
        "team/game",
        "id: game\nversion: 1.0.0\nlayer: base\npriority: 1\n",
    );
    pack(root, "mods/good", "id: good\nversion: 1.0.0\nlayer: mods\n");
    pack(
        root,
        "mods/sneaky",
        "id: sneaky\nversion: 1.0.0\nlayer: base\n",
    );
    pack(
        root,
        "mods/needy",
        "id: needy\nversion: 1.0.0\nlayer: mods\ndependencies:\n  - id: nowhere\n    min_version: 1.0.0\n",
    );
    let content = GameContent::mount(&GameFolders {
        content: root.join("content"),
        team_packs: Some(root.join("team")),
        mods: vec![root.join("mods")],
    })
    .unwrap();
    let ids: Vec<_> = content.vfs.packs().iter().map(MountedPack::id).collect();
    assert_eq!(ids, vec!["base", "game", "extra", "good"]);
    let skipped: Vec<_> = content
        .skipped_mods
        .iter()
        .map(|skipped| skipped.path.file_name().unwrap().to_str().unwrap())
        .collect();
    assert_eq!(skipped, vec!["sneaky", "needy"]);
    assert_eq!(
        content.vfs.packs()[0].origin,
        PackOrigin::Engine,
        "the content's packs are the engine's"
    );
    assert_eq!(content.vfs.packs()[3].origin, PackOrigin::Mod);
}

#[test]
fn the_team_packs_stay_out_when_the_content_has_a_game_pack() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    pack(
        root,
        "content/base",
        "id: base\nversion: 1.0.0\nlayer: base\n",
    );
    pack(
        root,
        "content/game",
        "id: game\nversion: 1.0.0\nlayer: base\n",
    );
    pack(root, "team/game", "id: game\nversion: 1.0.0\nlayer: base\n");
    let content = GameContent::mount(&GameFolders {
        content: root.join("content"),
        team_packs: Some(root.join("team")),
        mods: Vec::new(),
    })
    .unwrap();
    assert_eq!(content.vfs.packs().len(), 2);
    assert!(
        GameContent::mount(&GameFolders {
            content: root.join("team/empty_nowhere"),
            ..GameFolders::default()
        })
        .is_err()
    );
}
