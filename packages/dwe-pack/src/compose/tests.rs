use super::*;

fn contribution(pack_id: &str, layer: Layer, origin: PackOrigin, yaml: &str) -> Contribution {
    Contribution {
        pack_id: pack_id.to_owned(),
        layer,
        origin,
        file: format!("{pack_id}/data/maps.yaml"),
        document: serde_yaml_ng::from_str(yaml).unwrap(),
    }
}

fn base(yaml: &str) -> Contribution {
    contribution("base", Layer::Base, PackOrigin::Engine, yaml)
}

fn ids_and_indices(table: &ComposedTable) -> Vec<(String, i64)> {
    table.value["maps"]
        .as_sequence()
        .unwrap()
        .iter()
        .map(|entry| {
            (
                entry["id"].as_str().unwrap().to_owned(),
                entry["index"].as_i64().unwrap(),
            )
        })
        .collect()
}

const BASE: &str = "maps:\n- {id: area_a, index: 0, name: 1}\n- {id: area_b, index: 4, name: 2}\n\
                    doors:\n- {index: 0}\nmap_names: [one]\n";

#[test]
fn replaces_in_place_and_appends_with_the_next_index() {
    let modded = contribution(
        "my_mod",
        Layer::Mods,
        PackOrigin::Mod,
        "maps:\n- {id: area_a, name: 9}\n- {id: 'my_mod:meadow', name: 3}\nmap_names: [two]\n",
    );
    let table = compose_table(&[base(BASE), modded], &MAP_COMPOSITION).unwrap();
    assert_eq!(
        ids_and_indices(&table),
        vec![
            ("area_a".to_owned(), 0),
            ("area_b".to_owned(), 4),
            ("my_mod:meadow".to_owned(), 5)
        ]
    );
    assert_eq!(table.value["maps"][0]["name"].as_i64(), Some(9));
    // Other sections are replaced whole; untouched ones stay.
    assert_eq!(table.value["map_names"][0].as_str(), Some("two"));
    assert_eq!(table.value["doors"][0]["index"].as_i64(), Some(0));
    assert_eq!(
        table.engine_numbered,
        BTreeSet::from(["my_mod:meadow".to_owned()])
    );
    // The engine's index goes right after the entry's key.
    let keys: Vec<_> = table.value["maps"][2]
        .as_mapping()
        .unwrap()
        .keys()
        .map(|key| key.as_str().unwrap())
        .collect();
    assert_eq!(keys, vec!["id", "index", "name"]);
}

#[test]
fn a_mod_follows_the_namespace_and_index_rules() {
    let compose = |yaml: &str| {
        compose_table(
            &[
                base(BASE),
                contribution("my_mod", Layer::Mods, PackOrigin::Mod, yaml),
            ],
            &MAP_COMPOSITION,
        )
    };
    assert!(compose("maps:\n- {id: meadow}\n").is_err(), "no namespace");
    assert!(
        compose("maps:\n- {id: 'other:meadow'}\n").is_err(),
        "foreign"
    );
    assert!(
        compose("maps:\n- {id: 'my_mod:meadow', index: 9}\n").is_err(),
        "own index"
    );
    assert!(
        compose("maps:\n- {id: area_a, index: 3}\n").is_err(),
        "changed index"
    );
    assert!(
        compose("maps:\n- {id: area_a, index: 0}\n").is_ok(),
        "same index"
    );
    assert!(compose("maps: 1\n").is_err(), "not a list");
    assert!(
        compose("maps:\n- {id: area_a}\n- {id: area_a}\n").is_err(),
        "twice"
    );
    // A pack that only declares the base layer has none of the base's rights.
    let fake_base = contribution(
        "fake",
        Layer::Base,
        PackOrigin::Mod,
        "maps:\n- {id: meadow}\n",
    );
    assert!(compose_table(&[base(BASE), fake_base], &MAP_COMPOSITION).is_err());
}

#[test]
fn two_base_entries_cannot_share_an_index() {
    let error = compose_table(
        &[base(
            "maps:\n- {id: area_a, index: 0}\n- {id: area_b, index: 0}\n",
        )],
        &MAP_COMPOSITION,
    )
    .unwrap_err();
    assert!(error.to_string().contains("takes index 0"), "{error}");
}
