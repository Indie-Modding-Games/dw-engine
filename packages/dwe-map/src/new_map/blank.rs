//! A new map's table entry and, for a blank one, its document, collision and background.

use super::*;

/// A map's entry in the composed table, without the number the engine gave it.
pub(super) fn composed_entry(vfs: &Vfs, map: &str) -> Result<Mapping> {
    let composed = vfs
        .read_composed_table(&table_asset(), &MAP_COMPOSITION)?
        .value;
    let mut entry = composed
        .get("maps")
        .and_then(Value::as_sequence)
        .into_iter()
        .flatten()
        .find(|entry| entry.get("id").and_then(Value::as_str) == Some(map))
        .and_then(Value::as_mapping)
        .cloned()
        .ok_or_else(|| Error::Invalid(format!("data/maps has no map '{map}'")))?;
    entry.remove("index");
    Ok(entry)
}

/// A blank map's entry, its keys in the table's order.
pub(super) fn blank_entry() -> Mapping {
    let mut entry = Mapping::new();
    entry.insert("id".into(), Value::Null);
    entry.insert("filename".into(), Value::from("NEWMAP"));
    entry.insert("images_8bpp".into(), Value::from(0));
    entry.insert("images_4bpp".into(), Value::from(0));
    entry.insert("flags".into(), Value::from(BLANK_FLAGS));
    entry.insert("sound_id".into(), Value::from(0));
    entry.insert("fixed_time_of_day".into(), Value::from(true));
    entry.insert("has_npcs".into(), Value::from(false));
    entry.insert("doors".into(), Value::Null);
    entry.insert("toilet".into(), Value::Null);
    entry.insert("loading_name".into(), Value::from(0));
    entry
}

pub(super) fn check_tiles(tiles: IVec2) -> Result<()> {
    if tiles.x < 1 || tiles.y < 1 || tiles.x * tiles.y > MOST_TILES {
        return Err(Error::Invalid(format!(
            "a background has 1 to {MOST_TILES} tiles of {TILE_SIZE} pixels, not {} x {}",
            tiles.x, tiles.y
        )));
    }
    Ok(())
}

/// An empty map: the shape of the stack's first map, with a blank map's camera, no images,
/// objects, exits or NPCs, and walls wherever the camera does not show the ground.
pub(super) fn blank_document(vfs: &Vfs, table: &MapTable, tiles: IVec2) -> Result<MapDocument> {
    let mut document = table
        .maps
        .iter()
        .find_map(|entry| load_map(vfs, &entry.id).ok())
        .ok_or_else(|| Error::Invalid("the content has no map to take the shape of".to_owned()))?;
    document.camera = BLANK_CAMERA;
    document.tiles = Tiles {
        width: tiles.x,
        height: tiles.y,
        rows: (0..tiles.y)
            .map(|row| {
                (0..tiles.x)
                    .map(|column| (row * tiles.x + column).to_string())
                    .collect::<Vec<_>>()
                    .join(" ")
            })
            .collect(),
    };
    document.objects = None;
    document.npcs.clear();
    document.warps = (0..EXIT_COUNT)
        .map(|exit| Warp {
            exit,
            spawn: RawVec3::default(),
            rotation: 0,
            target_map: -1,
            target_map_id: None,
            target_exit: -1,
        })
        .collect();
    let camera = MapCamera::new(document.camera_desc());
    let size = document.camera_desc().background_size;
    let mut values = Vec::with_capacity((GRID_SIZE * GRID_SIZE) as usize);
    for row in 0..GRID_SIZE {
        for column in 0..GRID_SIZE {
            let shown = camera
                .project_to_background(world::cell_center(Cell::new(column, row)))
                .is_some_and(|point| {
                    point.pixel.cmpge(glam::Vec2::ZERO).all() && point.pixel.cmplt(size).all()
                });
            values.push(if shown { FREE } else { BLOCKED_BIT });
        }
    }
    document.collision = Collision::from_values(values)?;
    let source = &mut document.source;
    source.remove(ASSETS_FROM);
    source.insert("images".into(), Value::Sequence(Vec::new()));
    let unset = Value::Sequence(vec![Value::from(-1); 4]);
    let mut regions = Mapping::new();
    regions.insert("a".into(), unset.clone());
    regions.insert("b".into(), unset);
    source.insert("regions".into(), Value::Mapping(regions));
    // The count of NPC records the original stored next to them: none.
    for (key, value) in source.iter_mut() {
        if key.as_str().is_some_and(|key| key.ends_with("_count")) {
            *value = Value::from(0);
        }
    }
    // The NPC records of the shape's map go; the typed fields write the rest.
    source.insert("npcs".into(), Value::Sequence(Vec::new()));
    Ok(document)
}

/// A generated background: grey squares, one palette.
pub(super) fn checker_background(tiles: IVec2) -> Vec<u8> {
    let size = (tiles * TILE_SIZE).as_uvec2();
    let indices: Vec<u8> = (0..size.y)
        .flat_map(|y| (0..size.x).map(move |x| u8::from((x / CHECKER + y / CHECKER) % 2 == 1)))
        .collect();
    encode_indexed(size.x, size.y, &indices, &CHECKER_COLORS).expect("a generated PNG encodes")
}

/// The user's background: a PNG whose sides are whole tiles. The game reads indexed PNGs, so one
/// with more colours than a palette holds is refused, and one with fewer is turned into one.
pub(super) fn user_background(file: &Path) -> Result<(IVec2, Vec<u8>)> {
    let bytes = std::fs::read(file)
        .map_err(|error| Error::Invalid(format!("{}: {error}", file.display())))?;
    let invalid = |message: String| Error::Invalid(format!("{}: {message}", file.display()));
    let mut decoder = png::Decoder::new(Cursor::new(&bytes));
    decoder.set_transformations(png::Transformations::EXPAND | png::Transformations::STRIP_16);
    let mut reader = decoder
        .read_info()
        .map_err(|error| invalid(error.to_string()))?;
    let indexed = reader.info().color_type == png::ColorType::Indexed;
    let size = reader
        .output_buffer_size()
        .ok_or_else(|| invalid("the image is too big".to_owned()))?;
    let mut buffer = vec![0; size];
    let frame = reader
        .next_frame(&mut buffer)
        .map_err(|error| invalid(error.to_string()))?;
    let tile = TILE_SIZE as u32;
    if frame.width % tile != 0 || frame.height % tile != 0 {
        return Err(invalid(format!(
            "a background's sides are whole tiles of {tile} pixels, not {} x {}",
            frame.width, frame.height
        )));
    }
    let tiles = IVec2::new((frame.width / tile) as i32, (frame.height / tile) as i32);
    check_tiles(tiles).map_err(|error| invalid(error.to_string()))?;
    if indexed {
        return Ok((tiles, bytes));
    }
    let channels = frame.color_type.samples();
    let mut palette: Vec<[u8; 3]> = Vec::new();
    let mut lookup: BTreeMap<[u8; 3], u8> = BTreeMap::new();
    let mut indices = Vec::with_capacity((frame.width * frame.height) as usize);
    for pixel in buffer[..frame.buffer_size()].chunks_exact(channels) {
        let color = match channels {
            1 | 2 => [pixel[0]; 3],
            _ => [pixel[0], pixel[1], pixel[2]],
        };
        let index = match lookup.get(&color) {
            Some(&index) => index,
            None => {
                let Ok(index) = u8::try_from(palette.len()) else {
                    return Err(invalid(
                        "the image has more than 256 colours: save it as an indexed PNG (8 bits)"
                            .to_owned(),
                    ));
                };
                palette.push(color);
                lookup.insert(color, index);
                index
            }
        };
        indices.push(index);
    }
    let png = encode_indexed(frame.width, frame.height, &indices, &palette)
        .map_err(|error| invalid(error.to_string()))?;
    Ok((tiles, png))
}

fn encode_indexed(
    width: u32,
    height: u32,
    indices: &[u8],
    palette: &[[u8; 3]],
) -> std::result::Result<Vec<u8>, png::EncodingError> {
    let mut out = Vec::new();
    {
        let mut encoder = png::Encoder::new(&mut out, width, height);
        encoder.set_color(png::ColorType::Indexed);
        encoder.set_depth(png::BitDepth::Eight);
        encoder.set_palette(palette.concat());
        let mut writer = encoder.write_header()?;
        writer.write_image_data(indices)?;
    }
    Ok(out)
}
