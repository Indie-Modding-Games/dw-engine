//! Waits, sound, music and battles.

use super::*;

pub(super) const COMMANDS: &[Command] = &[
    cmd(
        "delay",
        "Wait frames",
        "Esperar fotogramas",
        &[n("frames")],
        true,
    ),
    cmd(
        "fadeout_hud",
        "Close text box",
        "Cerrar caja de texto",
        &[n("box")],
        true,
    ),
    cmd(
        "play_sound",
        "Sound",
        "Sonido",
        &[n("bank"), n("sound")],
        true,
    ),
    cmd("set_bgm", "Music", "Música", &[n("track")], true),
    cmd(
        "stop_bgm",
        "Stop music",
        "Parar música",
        &[n("unknown01")],
        false,
    ),
    cmd(
        "start_battle",
        "Start battle",
        "Empezar combate",
        &[n("unknown01")],
        true,
    ),
];
