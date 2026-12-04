//! The names of tools, save problems, bands, variants and game modes.

use super::*;

/// The name of a tool.
pub fn tool_name(tool: crate::tools::Tool) -> &'static str {
    match tool {
        crate::tools::Tool::Select => tool_select(),
        crate::tools::Tool::Brush => tool_brush(),
        crate::tools::Tool::Rectangle => tool_rectangle(),
        crate::tools::Tool::Fill => tool_fill(),
        crate::tools::Tool::Eyedropper => tool_eyedropper(),
    }
}
/// What a save found, said for the problems panel.
pub fn problem(problem: &dwe_map::save::Problem) -> String {
    use dwe_map::save::Problem;
    match problem {
        Problem::TargetBelowData { data_pack } => say!(
            format!(
                "The target package is below '{data_pack}', which brings the whole map: its patch would not apply."
            ),
            format!(
                "El paquete destino está debajo de «{data_pack}», que trae el mapa entero: su parche no se aplicaría."
            )
        ),
        Problem::NoData => say!(
            "No package brings this map.".to_owned(),
            "Ningún paquete trae este mapa.".to_owned()
        ),
        Problem::DoesNotLoad(message) => say!(
            format!("What was written does not load: {message}"),
            format!("Lo escrito no carga: {message}")
        ),
        Problem::ExitConflict { exit } => say!(
            format!(
                "Exit {exit}: the id and the original's index name different maps (the game disables it)."
            ),
            format!(
                "Salida {exit}: el id y el índice del original nombran mapas distintos (el juego la desactiva)."
            )
        ),
        Problem::UnknownMap { exit, id } => say!(
            format!("Exit {exit}: '{id}' is not a map."),
            format!("Salida {exit}: «{id}» no es ningún mapa.")
        ),
        Problem::DeadExit { exit } => say!(
            format!("Exit {exit}: it has trigger cells but leads nowhere (dead warp)."),
            format!(
                "Salida {exit}: tiene celdas de disparo pero no lleva a ningún sitio (warp muerto)."
            )
        ),
        Problem::BadTargetExit { exit, target_exit } => say!(
            format!("Exit {exit}: the destination exit {target_exit} does not exist (0 to 9)."),
            format!("Salida {exit}: la salida de destino {target_exit} no existe (0 a 9).")
        ),
        Problem::BadPath { slot } => say!(
            format!(
                "NPC {slot}: the route does not fit in the record (8 parts, 8 points at most)."
            ),
            format!("NPC {slot}: la ruta no cabe en el registro (8 partes, como mucho 8 puntos).")
        ),
        Problem::NpcSlotsInPatch => say!(
            "NPCs were added or removed: a patch cannot say that, save the whole map.".to_owned(),
            "Hay NPC añadidos o quitados: un parche no puede decirlo, guarda el mapa entero."
                .to_owned()
        ),
        Problem::Overridden { packs } => say!(
            format!(
                "Warning: a patch above ({}) changes the same thing; the game will see theirs.",
                packs.join(", ")
            ),
            format!(
                "Aviso: un parche de encima ({}) cambia lo mismo; el juego verá el suyo.",
                packs.join(", ")
            )
        ),
    }
}
/// A short word for a trigger value's band.
pub fn band_name(band: dwe_map::TriggerBand) -> String {
    match band {
        dwe_map::TriggerBand::Step => band_step().to_owned(),
        dwe_map::TriggerBand::Confirm => band_confirm().to_owned(),
        dwe_map::TriggerBand::Exit(exit) => format!("{} {exit}", band_exit()),
        dwe_map::TriggerBand::Toilet => band_toilet().to_owned(),
        dwe_map::TriggerBand::Other => band_other().to_owned(),
    }
}
/// A story number with its label from `story/names`, if it has one: `12 door_open`.
pub fn named(number: u32, name: Option<&str>) -> String {
    match name {
        Some(name) => format!("{number} {name}"),
        None => number.to_string(),
    }
}
/// The label of a background variant.
pub fn variant_name(variant: &str) -> String {
    match variant {
        "day" => variant_day().to_owned(),
        "dusk" => variant_dusk().to_owned(),
        "night" => variant_night().to_owned(),
        other => other.to_owned(),
    }
}
/// The game's mode as `status` and `live` name it.
pub fn game_mode(mode: &str) -> &str {
    match mode {
        "field" => pick("field", "campo"),
        "battle" => pick("battle", "batalla"),
        "movie" => pick("movie", "vídeo"),
        "title" => pick("title", "título"),
        "interview" => pick("initial questions", "preguntas iniciales"),
        other => other,
    }
}
