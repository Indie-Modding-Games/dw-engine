//! The connection to a running game.

use super::*;

texts! {
    live: "Live", "En vivo";
    live_endpoint_hint: "unix:/path/to/socket or tcp:PORT", "unix:/ruta/al/socket o tcp:PUERTO";
    live_connect: "Connect", "Conectar";
    live_disconnect: "Disconnect", "Desconectar";
    live_follow: "Go to the game's map", "Ir al mapa del juego";
    live_reload: "Reload the map in the game", "Recargar el mapa en el juego";
    live_overlay: "The game's debug layer", "Capa de depuración del juego";
    live_story: "Read the story", "Leer la historia";
    live_paused: "paused", "en pausa";
    live_reloaded: "Reloaded", "Recargado";
    story: "Story", "Historia";
    story_triggers: "Active triggers", "Disparadores activos";
    story_variables: "Variables other than 0", "Variables distintas de 0";
    live_off: "Not connected", "Sin conexión";
    live_on: "Connected", "Conectado";
    live_connecting: "Connecting…", "Conectando…";
    live_reconnecting: "Reconnecting", "Reconectando";
    live_game: "Game", "Juego";
    live_follow_mode: "Follow the game", "Seguir al juego";
    live_follow_hint:
        "When the game changes map, the editor opens that map (it asks first if there are unsaved \
         changes)",
        "Cuando el juego cambia de mapa, el editor abre ese mapa (pregunta antes si hay cambios \
         sin guardar)";
    live_preview: "Live preview", "Vista previa en vivo";
    live_preview_hint:
        "Shows this map's unsaved changes in the game. In memory only: nothing is written to \
         disk, and it is removed on save, on disconnect or on close",
        "Enseña en el juego los cambios sin guardar de este mapa. Solo en memoria: nada se \
         escribe en disco y se quita al guardar, al desconectar o al cerrar";
    live_preview_shown: "preview", "vista previa";
    live_preview_collision:
        "Preview: collision changed in place",
        "Vista previa: colisión cambiada en el sitio";
    live_preview_reentered: "Preview: map entered again", "Vista previa: mapa vuelto a entrar";
    live_preview_cleared: "Preview removed", "Vista previa quitada";
    live_pause: "Pause", "Pausa";
    live_resume: "Resume", "Seguir";
    live_step: "Step", "Paso";
    live_step_hint:
        "Advances one tick (1/60 s) while the game is paused",
        "Avanza un tick (1/60 s) con el juego en pausa";
    live_step_second: "+1 s", "+1 s";
    live_busy: "story running", "historia en curso";
    live_place_here: "Move the player here", "Llevar al jugador aquí";
    live_test_exit: "Test this exit", "Probar esta salida";
    live_test_exit_hint:
        "Puts the player on the exit's first cell and lets the game run so that it changes map",
        "Pone al jugador en la primera casilla de la salida y deja correr el juego para que \
         cambie de mapa";
    live_to_arrival: "Move the player to the arrival point", "Llevar al jugador a la llegada";
    live_placed: "Player placed", "Jugador colocado";
    live_player: "player", "jugador";
    live_partner: "partner", "compañero";
    live_npc: "NPC", "NPC";
    live_not_shown: "The game is on another map", "El juego está en otro mapa";
    live_log: "Game log", "Registro del juego";
    live_log_empty: "No warnings or errors", "Sin avisos ni errores";
    live_problems: "The game answered with errors", "El juego respondió con errores";
    clear: "Clear", "Limpiar";
    story_follow: "Refresh automatically", "Actualizar sola";
    story_filter_hint: "Filter by number or name", "Filtrar por número o nombre";
    story_script: "Map script", "Script del mapa";
    story_sections: "Running sections", "Secciones en curso";
    story_stage: "Stage", "Etapa";
    story_none: "none", "ninguna";
    story_trigger: "Trigger", "Disparador";
    story_variable: "Variable", "Variable";
    story_set_on: "Turn on", "Activar";
    story_set_off: "Turn off", "Quitar";
    story_set_value: "Set", "Poner";
    story_set_hint:
        "For testing events: writes to the game's story state (not while a script is running)",
        "Para probar eventos: escribe en el estado de la historia del juego (no mientras corre un \
         script)";
}
