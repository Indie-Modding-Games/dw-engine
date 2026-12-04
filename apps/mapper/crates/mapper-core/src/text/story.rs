//! The story: its events layer and panel.

use super::*;

// The story.
texts! {
    layer_events: "Events", "Eventos";
    not_saved: "unsaved", "sin guardar";
    too_many_npcs:
        "The map already has 8 NPCs, the most the game allows.",
        "El mapa ya tiene 8 NPC, los que el juego admite.";
    no_npc_template:
        "There is no NPC to copy in the content.",
        "No hay ningún NPC que copiar en el contenido.";
    no_entry_section:
        "The map has no entry section (script 0): the new NPC will not appear until a section \
         makes it appear.",
        "El mapa no tiene sección de entrada (script 0): el NPC nuevo no aparecerá hasta que una \
         sección lo haga aparecer.";
    no_code:
        "The open section or routine has no code.",
        "La sección o la rutina abierta no tiene código.";
    npcs_save_whole:
        "NPCs were added or removed: the whole map is saved (patches name the NPCs by their \
         position).",
        "Hay NPC añadidos o quitados: el mapa se guarda entero (los parches nombran los NPC por \
         su posición).";
    warps_by_hand:
        "The save changes map jumps of the story; extract field/script_warps again with",
        "El guardado cambia saltos de mapa de la historia; vuelve a sacar field/script_warps con";
    warps_made: "field/script_warps extracted again", "field/script_warps sacado de nuevo";
    warps_failed: "dwx script-warps failed", "dwx script-warps falló";

// The events layer and panel.
    events: "Events", "Eventos";
    event_map_entry: "On map entry", "Al entrar al mapa";
    event_map_loaded: "Map loaded", "Mapa cargado";
    event_step: "Step", "Pisar";
    event_confirm: "Button", "Botón";
    event_talk: "Talk NPC", "Hablar NPC";
    events_filter_hint: "Filter by type or section", "Filtrar por tipo o sección";
    events_none: "This map has no events.", "Este mapa no tiene eventos.";
    event_missing:
        "The script has no such section: nothing happens (it is created when you edit it)",
        "El script no tiene esta sección: no pasa nada (se crea al editarla)";
    event_patched: "patched by", "parcheado por";
    event_open_hint:
        "Click: open the section and centre the view",
        "Clic: abrir la sección y centrar la vista";
    jump_hint:
        "Click: open the destination map at that exit",
        "Clic: abrir el mapa de destino en esa salida";
    jump_always: "Always", "Siempre";
    jump_when: "When", "Cuando";
    test_event: "Test", "Probar";
    test_event_hint:
        "Test the event in the connected game",
        "Probar el evento en el juego conectado";
    test_event_offline:
        "Connect a game (Live) to test events",
        "Conecta un juego (En vivo) para probar eventos";
}
/// The kind of an event, in words.
pub fn event_kind(kind: dwe_story::EventKind) -> String {
    use dwe_story::EventKind;
    match kind {
        EventKind::MapEntry => event_map_entry().to_owned(),
        EventKind::MapLoaded => event_map_loaded().to_owned(),
        EventKind::Step => event_step().to_owned(),
        EventKind::Confirm => event_confirm().to_owned(),
        EventKind::Talk { slot } => format!("{} {slot}", event_talk()),
    }
}
/// A section of a script: `script 12 · section 0x33`.
pub fn section_name(script: u16, section: u16) -> String {
    say!(
        format!("script {script} · section {section:#04x}"),
        format!("script {script} · sección {section:#04x}")
    )
}
/// Where a jump of the story goes: `→ area_b exit 2`, or another script's section.
pub fn jump_label(jump: &dwe_story::events::Jump) -> String {
    match &jump.to_map {
        Some(map) => say!(
            format!("→ {map} exit {}", jump.exit),
            format!("→ {map} salida {}", jump.exit)
        ),
        None if jump.file_jump => say!(
            format!("→ script {} section {:#04x}", jump.map_index, jump.section),
            format!("→ script {} sección {:#04x}", jump.map_index, jump.section)
        ),
        None => say!(
            format!("→ map {} exit {}", jump.map_index, jump.exit),
            format!("→ mapa {} salida {}", jump.map_index, jump.exit)
        ),
    }
}
/// The label of map changes whose arrows end at one point: the label with how many there are
/// when they are alike, else the first and how many more.
pub fn jump_pile(labels: &[&str]) -> String {
    match labels {
        [] => String::new(),
        [only] => (*only).to_owned(),
        [first, rest @ ..] if rest.iter().all(|label| label == first) => {
            format!("{first} ×{}", labels.len())
        }
        [first, rest @ ..] => say!(
            format!("{first} (+{} more)", rest.len()),
            format!("{first} (+{} más)", rest.len())
        ),
    }
}
/// How many jumps an event has, for its row.
pub fn jump_count(count: usize) -> String {
    match count {
        1 => pick("1 jump", "1 salto").to_owned(),
        count => say!(format!("{count} jumps"), format!("{count} saltos")),
    }
}
