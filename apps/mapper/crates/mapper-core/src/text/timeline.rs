//! The timeline of a section.

use super::*;

texts! {
// The timeline of a section.
    cue_walk: "Walk here", "Andar aquí";
    cue_turn: "Turn towards here", "Girar hacia aquí";
    cue_delay: "Wait", "Esperar";
    cue_camera: "Camera here", "Cámara aquí";
    cue_camera_entity: "Camera on the character", "Cámara al personaje";
    cue_animation: "Animation", "Animación";
    cue_text: "Text", "Texto";
    cue_new_line: "…", "…";
    cue_keeps_end:
        "The section's end (return) stays last: it does not move or get passed",
        "El final de la sección (return) se queda el último: no se mueve ni se pasa por encima";
    no_section_open: "No section is open", "No hay ninguna sección abierta";
    play_from_routine:
        "\"Play from here\" starts at a line of the section, not of a routine: go back to the \
         section",
        "«Reproducir desde aquí» empieza en una línea de la sección, no de una rutina: vuelve a \
         la sección";
    play_header:
        "dwe mapper: play from here (sent to the game, never saved)",
        "dwe mapper: play from here (sent to the game, never saved)";
    timeline: "Timeline", "Línea de tiempo";
    timeline_hint:
        "Shows the section as a timeline under the map: who moves, how long each command lasts \
         and what waits for what",
        "Muestra la sección como una línea de tiempo bajo el mapa: quién se mueve, cuánto dura \
         cada orden y qué espera a qué";
    timeline_empty:
        "Open a section (Events or click an event) to see its timeline",
        "Abre una sección (Eventos o clic en un evento) para ver su línea de tiempo";
    timeline_zoom: "Zoom", "Zoom";
    timeline_add: "Add at the cursor:", "Añadir en el cursor:";
    timeline_add_hint:
        "Adds the command after the one running at the cursor, for the character of the picked \
         command (the player if it has none); \"here\" is where that character or the camera is \
         at the cursor (on the map, right click → \"here\" uses the clicked point)",
        "Añade la orden detrás de la que corre en el cursor, para el personaje de la orden \
         elegida (el jugador si no tiene); «aquí» es donde está ese personaje o la cámara en el \
         cursor (en el mapa, clic derecho → «aquí» usa el punto del clic)";
    cue_earlier: "Earlier", "Antes";
    cue_later: "Later", "Después";
    cue_move_hint:
        "Swaps the picked command with its neighbour in the same block",
        "Cambia la orden elegida de sitio con su vecina del mismo bloque";
    cue_edge_hint:
        "Drag the right edge to change the frames of the wait or the movement",
        "Arrastra el borde derecho para cambiar los cuadros de la espera o del movimiento";
    play: "Play", "Reproducir";
    play_hint:
        "Prepares the game like \"Test event\" (story, place, reload) and starts the section",
        "Prepara el juego como «Probar evento» (historia, sitio, recarga) y arranca la sección";
    play_from_here: "Play from here", "Reproducir desde aquí";
    play_from_here_hint:
        "Starts the section at the picked command: first it places everyone and the camera where \
         the model has them and applies the earlier state commands, without waits",
        "Arranca la sección en la orden elegida: antes coloca a todos y la cámara donde el modelo \
         los tiene y aplica las órdenes de estado anteriores, sin esperas";
    play_title: "Play in the game", "Reproducir en el juego";
    play_starts: "Then the section starts in the game.", "Después arranca la sección en el juego.";
    play_offline:
        "Connect a game (Live panel) to play",
        "Conecta un juego (panel En vivo) para reproducir";
    play_needs_cue:
        "Pick a command of the section (in the timeline or in the editor)",
        "Elige una orden de la sección (en la línea de tiempo o en el editor)";
    timeline_follow: "Follow the game", "Seguir al juego";
    timeline_follow_hint:
        "The cursor goes to the command the game is at (it reads the story state four times a \
         second)",
        "El cursor va a la orden por la que va el juego (lee el estado de la historia cuatro \
         veces por segundo)";
    timeline_frame: "+1 frame", "+1 cuadro";
    timeline_frame_hint:
        "With the game paused: advances one frame of the original (3 ticks)",
        "Con el juego en pausa: avanza un cuadro del original (3 ticks)";
    timeline_game_at: "The game is at", "El juego va por";
    timeline_game_idle: "The game is not running this section", "El juego no corre esta sección";
    drift_label: "Game-model drift", "Desvío juego-modelo";
    drift_hint:
        "Distance between where each character is in the game and where the model puts it at the \
         cursor (world units; 100 = one cell)",
        "Distancia entre donde está cada personaje en el juego y donde lo pone el modelo en el \
         cursor (unidades del mundo; 100 = una celda)";
    hold_runs:
        "does not block: the next command starts at the same time",
        "no bloquea: la siguiente orden empieza a la vez";
    hold_frames:
        "blocks: the section waits these frames",
        "bloquea: la sección espera estos cuadros";
    hold_player: "waits for the player", "espera al jugador";
    hold_movement: "waits for the movement to end", "espera a que acabe el movimiento";
    hold_ends: "ends the section", "termina la sección";
    cue_estimated: "estimated", "estimado";
    cue_cut:
        "cut by the next command of the same character",
        "cortado por la orden siguiente del mismo personaje";
    cue_from_routine: "from the routine", "de la rutina";
    track_player: "Player", "Jugador";
    track_partner: "Partner", "Compañero";
    track_camera: "Camera", "Cámara";
    track_text: "Text", "Texto";
    track_audio: "Audio", "Audio";
    track_wait: "Waits", "Esperas";
    track_story: "State", "Estado";
}
/// A timeline track's name.
pub fn track_name(track: dwe_story::Track) -> String {
    use dwe_story::Track;
    use dwe_story::sequence::{PARTNER, PLAYER};
    match track {
        Track::Actor(PLAYER) => track_player().to_owned(),
        Track::Actor(PARTNER) => track_partner().to_owned(),
        Track::Actor(id) => format!("NPC {id}"),
        Track::Camera => track_camera().to_owned(),
        Track::Text => track_text().to_owned(),
        Track::Audio => track_audio().to_owned(),
        Track::Wait => track_wait().to_owned(),
        Track::Story => track_story().to_owned(),
    }
}
/// A length in frames of the original, and in seconds.
pub fn frames(frames: u32) -> String {
    let seconds = frames as f32 / dwe_story::sequence::FRAMES_PER_SECOND as f32;
    say!(
        format!("{frames} frames ({seconds:.1} s)"),
        format!("{frames} cuadros ({seconds:.1} s)")
    )
}
/// What the link says once the game started a section.
pub fn story_ran(script: u16, section: u16, sent: bool) -> String {
    let name = section_name(script, section);
    match (sent, language()) {
        (false, Language::English) => format!("{name} running"),
        (true, Language::English) => format!("{name} running from here"),
        (false, Language::Spanish) => format!("{name} en marcha"),
        (true, Language::Spanish) => format!("{name} en marcha desde aquí"),
    }
}
/// A character's drift: its name and the distance.
pub fn drift(name: &str, units: f32) -> String {
    format!("{name} {units:.0}")
}
