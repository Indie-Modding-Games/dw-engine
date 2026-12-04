//! The editor's frame: menus, layers, cells, tools, save targets, settings and the map's objects.

use super::*;

texts! {
    app_title: "dwe mapper", "dwe mapper";

    menu_file: "File", "Archivo";
    open_content: "Open content folder…", "Abrir carpeta de contenido…";
    no_content:
        "Open a content folder (the base package and the others) with File or --content.",
        "Abre una carpeta de contenido (el paquete base y los demás) con Archivo o --content.";
    no_map: "Pick a map from the list on the left.", "Elige un mapa en la lista de la izquierda.";
    quit: "Quit", "Salir";

    maps: "Maps", "Mapas";
    filter_hint: "Filter by id or name", "Filtrar por id o nombre";
    group_by: "Group by", "Agrupar por";
    group_by_name: "Area name", "Nombre de zona";
    group_by_prefix: "Id prefix", "Prefijo del id";
    unnamed_group: "(unnamed)", "(sin nombre)";

    layers: "Layers", "Capas";
    layer_walls: "Walls", "Paredes";
    layer_triggers: "Triggers", "Disparadores";
    layer_exits: "Exits", "Salidas";
    layer_npcs: "NPCs", "NPC";
    layer_waypoints: "Waypoints", "Puntos de ruta";
    layer_doors: "Doors", "Puertas";
    layer_toilet: "Toilet", "Baño";
    layer_grid: "Grid", "Rejilla";
    layer_live: "Game", "Juego";

    time_of_day: "Background", "Fondo";
    variant_day: "Day", "Día";
    variant_dusk: "Dusk", "Atardecer";
    variant_night: "Night", "Noche";

    fit_view: "Fit", "Encajar";
    back: "Back", "Atrás";

    map_info: "Map", "Mapa";
    exits: "Exits", "Salidas";
    npcs: "NPCs", "NPC";
    hover: "Cursor", "Cursor";
    cell: "Cell", "Celda";
    world: "World", "Mundo";
    original: "Original", "Original";
    value: "Value", "Valor";
    go: "Go", "Ir";
    nowhere: "no destination", "sin destino";
    conflict:
        "conflicting destination (the game disables it)",
        "destino en conflicto (el juego la desactiva)";
    unknown_id:
        "unknown id; it follows the original's index",
        "id desconocido; va por el índice del original";
    no_trigger_cells: "no trigger cells", "sin celdas de disparo";
    no_background:
        "This map has no background in the packages.",
        "Este mapa no tiene fondo en los paquetes.";
    patched_by: "patched by", "parcheado por";
    exit_patched_by: "patch from", "parche de";

    kind_free: "free", "libre";
    kind_blocked: "wall", "pared";
    band_step: "on step", "al pisar";
    band_confirm: "on confirm", "al confirmar";
    band_exit: "exit", "salida";
    band_toilet: "toilet", "baño";
    band_other: "unused", "sin uso";
}
texts! {
    skipped_mod: "Mod left out", "Mod que se queda fuera";
    archives_not_read:
        ".pak archives the editor does not read (folders only)",
        "Archivos .pak que el editor no lee (solo carpetas)";
    default_bands: "the original's bands are used", "se usan las bandas del original";

    menu_edit: "Edit", "Editar";
    reload_content: "Reload content", "Recargar contenido";
    undo: "Undo", "Deshacer";
    redo: "Redo", "Rehacer";
    save_patch: "Save (patch)", "Guardar (parche)";
    save_whole: "Save whole map", "Guardar mapa completo";
    shortcuts: "Keyboard shortcuts", "Atajos de teclado";

    tools: "Tools", "Herramientas";
    tool_select: "Select", "Seleccionar";
    tool_brush: "Brush", "Pincel";
    tool_rectangle: "Rectangle", "Rectángulo";
    tool_fill: "Fill", "Relleno";
    tool_eyedropper: "Eyedropper", "Cuentagotas";
    brush_size: "Size", "Tamaño";
    paint_value: "Value", "Valor";
    value_wall: "Wall", "Pared";
    value_free: "Free", "Libre";
    value_step: "On step", "Al pisar";
    value_confirm: "On confirm", "Al confirmar";
    value_exit: "Exit", "Salida";
    value_toilet: "Toilet", "Baño";
    value_raw: "Raw", "Crudo";

    inspector: "Selection", "Selección";
    nothing_selected:
        "Nothing selected: pick an exit, an NPC, a waypoint, a door or the toilet with Select.",
        "Nada seleccionado: elige una salida, un NPC, un punto de ruta, una puerta o el baño con \
         Seleccionar.";
    exit: "Exit", "Salida";
    target_map: "Destination map", "Mapa de destino";
    target_map_none: "(none)", "(ninguno)";
    target_index: "Original's index", "Índice del original";
    target_exit: "Destination exit", "Salida de destino";
    arrival: "Arrival (x, y, z)", "Llegada (x, y, z)";
    facing: "Facing", "Orientación";
    paint_exit_cells: "Paint its cells", "Pintar sus celdas";
    erase_cells: "Erase cells (free)", "Borrar celdas (libre)";
    open_target: "Open the destination", "Abrir el destino";
    npc: "NPC", "NPC";
    position: "Position (x, y, z)", "Posición (x, y, z)";
    npc_fields: "Fields", "Campos";
    path: "Route", "Ruta";
    part_wait: "wait", "esperar";
    part_walk: "walk", "andar";
    part_run: "run", "correr";
    add_point: "Add point", "Añadir punto";
    remove_point: "Remove", "Quitar";
    up: "Up", "Subir";
    down: "Down", "Bajar";
    frames_unit: "frames", "fotogramas";
    read_only: "Read only", "Solo lectura";
    camera: "Camera", "Cámara";
    lights: "Lights", "Luces";
    objects: "Objects", "Objetos";

    save: "Save", "Guardar";
    target: "Target", "Destino";
    no_target:
        "Pick the target package before saving (File → Target).",
        "Elige el paquete destino antes de guardar (Archivo → Destino).";
    target_mod: "mod", "mod";
    target_team: "team", "equipo";
    new_pack: "New mod package…", "Nuevo paquete de mod…";
    no_targets:
        "No package in the content can be written to: create a new one.",
        "Ningún paquete del contenido se puede escribir: crea uno nuevo.";
    pick_folder: "Pick…", "Elegir…";
    new_pack_id: "New package id", "Id del paquete nuevo";
    new_pack_folder: "Mods folder", "Carpeta de mods";
    new_pack_create: "Create", "Crear";
    bad_pack_id:
        "Invalid package id (1 to 64 of a-z, 0-9 and _)",
        "Id de paquete no válido (1 a 64 de a-z, 0-9 y _)";
    pack_exists: "Already exists", "Ya existe";
    pack_not_mounted:
        "The new package was not mounted (see the mods that are left out)",
        "El paquete nuevo no se montó (mira los mods que se quedan fuera)";
    save_refused: "Not saved: see the problems.", "No se guardó: mira los problemas.";
    save_failed: "Could not write", "No se pudo escribir";
    nothing_to_save: "nothing to write", "nada que escribir";
    saved_in: "Saved in", "Guardado en";
    save_problems: "Problems when saving", "Problemas al guardar";
    reload_on_save: "Reload on save", "Recargar al guardar";
    dirty: "unsaved", "sin guardar";
    unsaved_title: "Unsaved changes", "Cambios sin guardar";
    unsaved_question: "The map has unsaved changes.", "El mapa tiene cambios sin guardar.";
    unsaved_save: "Save", "Guardar";
    unsaved_discard: "Discard", "Descartar";
    unsaved_cancel: "Cancel", "Cancelar";
}
/// The description of a pack the editor creates, by language code: the manifest keeps every
/// language, so the pack reads right whatever language the game or a tool is in.
pub const NEW_PACK_DESCRIPTION: [(&str, &str); 2] = [
    ("en", "Map changes made with dwe-mapper"),
    ("es", "Cambios de mapas hechos con dwe-mapper"),
];
// NPC slots, doors and the toilet.
texts! {
    add_npc: "Add NPC", "Añadir NPC";
    add_npc_here: "Add an NPC here", "Añadir un NPC aquí";
    remove_npc: "Remove the last NPC", "Quitar el último NPC";
    remove_npc_hint:
        "Only the last one can be removed: the story names NPCs by their number",
        "Solo se puede quitar el último: la historia nombra los NPC por su número";
    door: "Door", "Puerta";
    door_model: "Model", "Modelo";
    door_no_model: "no model", "sin modelo";
    rotation: "Rotation", "Giro";
    add_door: "Add door", "Añadir puerta";
    no_free_door: "All the map's doors have a model", "Todas las puertas del mapa tienen modelo";
    toilet: "Toilet", "Baño";
    toilet_first: "Point 1 (x, z)", "Punto 1 (x, z)";
    toilet_second: "Point 2 (x, z)", "Punto 2 (x, z)";
    toilet_hint:
        "The partner runs to point 1 and then to point 2",
        "El compañero corre al punto 1 y después al 2";
    add_toilet: "Add toilet", "Añadir baño";
    remove_toilet: "Remove toilet", "Quitar baño";
    add_things: "Add to the map", "Añadir al mapa";
}
texts! {
// The file menu and the settings.
    revert: "Revert", "Revertir";
    revert_question:
        "Discard this map's unsaved changes?",
        "¿Descartar los cambios sin guardar de este mapa?";
    settings: "Settings…", "Ajustes…";
    settings_title: "Settings", "Ajustes";
    dwx_path: "dwx program", "Programa dwx";
    dwx_path_hint: "/path/to/dwx", "/ruta/a/dwx";
    dwx_help:
        "With it, a save that changes map jumps of the story extracts field/script_warps again by \
         itself. Without it, the editor tells you the command to run:",
        "Con él, un guardado que cambia saltos de mapa de la historia vuelve a sacar \
         field/script_warps solo. Sin él, el editor dice el comando que hay que ejecutar:";
    dwx_clear: "Remove", "Quitar";
    pack_placeholder: "<package>", "<paquete>";
    story_problems: "Story problems when saving", "Problemas de la historia al guardar";
}
