use super::*;

#[test]
fn the_original_bands() {
    let bands = TriggerBands::default();
    assert_eq!(bands.band(50), TriggerBand::Other);
    assert_eq!(bands.band(51), TriggerBand::Step);
    assert_eq!(bands.band(79), TriggerBand::Step);
    assert_eq!(bands.band(80), TriggerBand::Confirm);
    assert_eq!(bands.band(109), TriggerBand::Confirm);
    assert_eq!(bands.band(110), TriggerBand::Exit(0));
    assert_eq!(bands.band(119), TriggerBand::Exit(9));
    assert_eq!(bands.band(120), TriggerBand::Toilet);
    assert_eq!(bands.band(121), TriggerBand::Other);
    assert_eq!(bands.exit_trigger(3), Some(113));
    assert_eq!(bands.exit_trigger(10), None);
}

const ORIGINAL: &str = "step:\n  first: 51\n  last: 79\nconfirm:\n  first: 80\n  last: 109\n\
                        exits:\n  first: 110\n  last: 119\ntoilet: 120\nblocked_bit: 128\n";

/// The original's document with one part replaced.
fn with(part: &str, replacement: &str) -> String {
    assert!(ORIGINAL.contains(part), "{part}");
    ORIGINAL.replacen(part, replacement, 1)
}

fn error_of(yaml: &str) -> String {
    TriggerBands::parse(yaml).unwrap_err().to_string()
}

#[test]
fn the_document_of_the_original_bands_gives_the_default() {
    assert_eq!(
        TriggerBands::parse(ORIGINAL).unwrap(),
        TriggerBands::default()
    );
}

#[test]
fn the_bands_read_from_a_document_move_the_cells_meaning() {
    let bands = TriggerBands::parse(&with(
        "  first: 110\n  last: 119\n",
        "  first: 20\n  last: 24\n",
    ))
    .unwrap();
    assert_eq!(bands.band(22), TriggerBand::Exit(2));
    assert_eq!(bands.band(110), TriggerBand::Other);
    assert_eq!(bands.exit_trigger(4), Some(24));
    assert_eq!(bands.exit_trigger(5), None);
    assert_eq!(bands.band(60), TriggerBand::Step);
}

#[test]
fn refuses_bands_that_are_no_trigger_cells_or_overlap() {
    let cases = [
        (
            with("first: 51\n  last: 79", "first: 79\n  last: 51"),
            "step: first is past last",
        ),
        (
            with("first: 80\n  last: 109", "first: 70\n  last: 109"),
            "step and confirm share values",
        ),
        (
            with("toilet: 120", "toilet: 115"),
            "exits and toilet share values",
        ),
        (
            with("toilet: 120", "toilet: 128"),
            "toilet: the values must be 1 to 127",
        ),
        (
            with("first: 51", "first: 0"),
            "step: the values must be 1 to 127",
        ),
        (
            with("last: 119\ntoilet: 120", "last: 121\ntoilet: 122"),
            "exits: a map has at most 10 exits",
        ),
        (
            with("blocked_bit: 128", "blocked_bit: 64"),
            "blocked_bit is fixed by the map format: it must be 128",
        ),
        (
            with("toilet: 120", "toilet: 120\nwater: 121"),
            "unknown key 'water'",
        ),
        (with("toilet: 120\n", ""), "has no 'toilet'"),
    ];
    for (yaml, expected) in cases {
        let error = error_of(&yaml);
        assert!(error.starts_with("field triggers: "), "{error}");
        assert!(error.contains(expected), "{error} lacks {expected}");
    }
}

#[test]
fn loads_the_winning_document_or_the_default() {
    let dir = tempfile::tempdir().unwrap();
    let pack = |name: &str, layer: &str, priority: i32| {
        let root = dir.path().join(name);
        std::fs::create_dir_all(root.join("field")).unwrap();
        std::fs::write(
            root.join("pack.yaml"),
            format!("id: {name}\nversion: 1.0.0\nlayer: {layer}\npriority: {priority}\n"),
        )
        .unwrap();
        dwe_pack::PackLocation {
            root,
            origin: dwe_pack::PackOrigin::Engine,
        }
    };
    let base = pack("base", "base", 0);
    let vfs = Vfs::mount(std::slice::from_ref(&base)).unwrap();
    assert_eq!(TriggerBands::load(&vfs).unwrap(), TriggerBands::default());

    let game = pack("game", "base", 1);
    std::fs::write(
        game.root.join("field/triggers.yaml"),
        with("toilet: 120", "toilet: 121"),
    )
    .unwrap();
    let vfs = Vfs::mount(&[base.clone(), game.clone()]).unwrap();
    assert_eq!(TriggerBands::load(&vfs).unwrap().toilet, 121);

    let higher = pack("higher", "mods", 0);
    std::fs::write(
        higher.root.join("field/triggers.yaml"),
        with("toilet: 120", "toilet: 122"),
    )
    .unwrap();
    let vfs = Vfs::mount(&[base.clone(), game.clone(), higher.clone()]).unwrap();
    assert_eq!(TriggerBands::load(&vfs).unwrap().toilet, 122);

    std::fs::write(higher.root.join("field/triggers.yaml"), "step: 1\n").unwrap();
    let vfs = Vfs::mount(&[base, game, higher]).unwrap();
    assert!(TriggerBands::load(&vfs).is_err());
}
