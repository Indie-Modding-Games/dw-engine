//! The section editor, the trigger cells' sections and testing an event.

use super::*;

// The section editor.
texts! {
    section_editor: "Section", "Sección";
    origin_module: "Module", "Módulo";
    origin_patched: "Patched by", "Parcheado por";
    tab_structure: "Structure", "Estructura";
    tab_lua: "Lua", "Lua";
    no_section_code:
        "The script has no such section: editing it creates it in the draft.",
        "El script no tiene esta sección: al editarla se crea en el borrador.";
    empty_block: "(empty)", "(vacío)";
    arm_elseif: "Or if", "O si";
    arm_else: "Otherwise", "Si no";
    delete_stmt: "Delete", "Borrar";
    open_routine: "Open routine", "Abrir rutina";
    back_to_section: "Back to the section", "Volver a la sección";
    routine: "Routine", "Rutina";
    palette: "Palette", "Paleta";
    palette_filter_hint: "Filter commands", "Filtrar comandos";
    palette_plain: "Commands", "Comandos";
    palette_ends:
        "Change map or script (they end the section)",
        "Cambian de mapa o de script (acaban la sección)";
    palette_blocks: "Blocks", "Bloques";
    new_if: "If…", "Si…";
    new_end: "End", "Fin";
    insert_inside: "Insert inside the selected block", "Insertar dentro del bloque seleccionado";
    insert_hint:
        "The new line goes after the selected line (at the end if there is none)",
        "Lo nuevo va después de la línea seleccionada (al final si no hay ninguna)";
    operands: "Operands", "Operandos";
    nothing_to_edit:
        "This line has no fields: change it in the Lua tab.",
        "Esta línea no tiene campos: cámbiala en la pestaña Lua.";
    select_a_line: "Pick a line to change its fields.", "Elige una línea para cambiar sus campos.";
    text_key: "Key", "Clave";
    text_line: "Line", "Línea";
    new_line: "New line", "Línea nueva";
    new_line_hint:
        "Gives this command a key of its own with the current text, to change it without touching \
         other places",
        "Da a este comando una clave propia con el texto de ahora, para cambiarlo sin tocar otros \
         sitios";
    text_line_hint:
        "Applies when you leave the field; it changes the line in every place that uses the key",
        "Se aplica al salir del campo; cambia la línea en todos los sitios que usan la clave";
    entity_player: "player", "jugador";
    entity_partner: "partner", "compañero";
    entity_npc: "NPC", "NPC";
    section_none: "no section", "sin sección";
    condition: "Condition", "Condición";
    quick_trigger_on: "trigger on", "disparador encendido";
    quick_trigger_off: "trigger off", "disparador apagado";
    quick_var: "variable", "variable";
    quick_other: "other (write it in Lua)", "otra (escríbela en Lua)";
    apply: "Apply", "Aplicar";
    expr_hint: "Lua; Enter to apply", "Lua; Intro para aplicar";
    lua_ok: "Lua is valid", "Lua correcto";
    lua_apply_hint:
        "Replaces the section's code with this one (one undo step)",
        "Cambia el código de la sección por este (un paso de deshacer)";
    revert_section: "Revert section", "Revertir sección";
    revert_section_hint:
        "Removes the section from the target package's draft: it runs as the packages have it",
        "Quita la sección del borrador del paquete destino: corre como la tienen los paquetes";
    close: "Close", "Cerrar";
    section_no_target:
        "No target package: the changes show, but to save them pick one in File → Target.",
        "Sin paquete destino: los cambios se ven, pero para guardarlos elige uno en Archivo → \
         Destino.";
}
/// The origin line of the section editor.
pub fn origin(patched_by: Option<&str>) -> String {
    match patched_by {
        Some(patch) => format!("{} {patch}", origin_patched()),
        None => origin_module().to_owned(),
    }
}
/// A Lua error said for the editor: `line 3: …`.
pub fn lua_error(error: &dwe_story::Error) -> String {
    match error {
        dwe_story::Error::Syntax { line, message } => {
            say!(
                format!("line {line}: {message}"),
                format!("línea {line}: {message}")
            )
        }
        other => other.to_string(),
    }
}
/// The label of an arm of an `if` (the first is the statement's own line).
pub fn arm_label(arm: usize) -> &'static str {
    if arm == 0 { condition() } else { arm_elseif() }
}
// Trigger cells and their sections.
texts! {
    pick_section: "Section…", "Sección…";
    section_exists: "exists", "existe";
    section_missing: "does not exist", "no existe";
    no_map_script: "the map has no script", "el mapa no tiene script";
    open_section: "Open section", "Abrir sección";
    hover_event: "Event", "Evento";
    last_event_hint: "The last event under the cursor", "El último evento bajo el cursor";
}
/// What a trigger value runs: `Step → section 0x33 (script 12)`.
pub fn trigger_section(confirm: bool, section: u16, script: Option<u16>) -> String {
    let kind = if confirm {
        event_confirm()
    } else {
        event_step()
    };
    match script {
        Some(script) => say!(
            format!("{kind} → section {section:#04x} (script {script})"),
            format!("{kind} → sección {section:#04x} (script {script})")
        ),
        None => format!(
            "{kind} → {} {section:#04x} ({})",
            pick("section", "sección"),
            no_map_script()
        ),
    }
}
// "Probar evento".
texts! {
    test_title: "Test event", "Probar evento";
    test_writes: "Written to the game's story", "Se escribe en la historia del juego";
    test_no_writes: "Nothing to write", "Nada que escribir";
    test_unsaved:
        "There are unsaved changes: the game runs what is saved (Ctrl+S before testing).",
        "Hay cambios sin guardar: el juego corre lo guardado (Ctrl+S antes de probar).";
    test_to_selected:
        "To also reach the line picked in the editor",
        "Para llegar también a la línea elegida en el editor";
    test_others:
        "Conditions that cannot be set (meet them by hand)",
        "Condiciones que no se pueden poner (cúmplelas a mano)";
    test_place: "The player goes to", "El jugador va a";
    test_no_place:
        "The event runs on entry: only the map is reloaded",
        "El evento corre al entrar: solo se recarga el mapa";
    test_press: "Then confirm is pressed", "Después se pulsa confirmar";
    test_run: "Test", "Probar";
    test_cancel: "Cancel", "Cancelar";
    test_running: "Testing the event…", "Probando el evento…";
    test_busy:
        "The game is running a story script and does not allow writing to the story: wait for it \
         to end (or skip its dialogues) and test again.",
        "El juego está corriendo un script de historia y no deja escribir en ella: espera a que \
         acabe (o pasa sus diálogos) y vuelve a probar.";
    test_no_reload:
        "The game did not reload the map in time: try again.",
        "El juego no volvió a cargar el mapa a tiempo: prueba otra vez.";
    test_diff: "What the test changed", "Lo que cambió la prueba";
    test_diff_none: "The story did not change", "La historia no cambió";
    test_skipped: "Cannot be written (outside 0 to 255)", "No se puede escribir (fuera de 0 a 255)";
}
/// A story write of the test, said: `trigger 12 door_open: on`.
pub fn need_trigger(name: &str, on: bool) -> String {
    say!(
        format!("trigger {name}: {}", on_off(on)),
        format!("disparador {name}: {}", on_off(on))
    )
}
pub fn need_var(name: &str, value: i64) -> String {
    say!(
        format!("variable {name} = {value}"),
        format!("variable {name} = {value}")
    )
}
pub fn on_off(on: bool) -> &'static str {
    if on {
        pick("on", "encendido")
    } else {
        pick("off", "apagado")
    }
}
/// A trigger that changed: `trigger 12 door_open: off → on`.
pub fn trigger_change(name: &str, on: bool) -> String {
    say!(
        format!("trigger {name}: {} → {}", on_off(!on), on_off(on)),
        format!("disparador {name}: {} → {}", on_off(!on), on_off(on))
    )
}
pub fn var_change(name: &str, before: i64, after: i64) -> String {
    format!("variable {name}: {before} → {after}")
}
