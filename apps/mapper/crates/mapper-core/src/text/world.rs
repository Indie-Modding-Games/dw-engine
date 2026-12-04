//! The world graph, its checks, and creating and renaming maps.

use super::*;

texts! {
    script_warp: "script warp", "warp de script";
    check_missing_map: "leads to a map that does not exist", "lleva a un mapa que no existe";
    check_missing_exit: "leads to an exit that does not exist", "lleva a una salida que no existe";
    check_fallback:
        "its id is not any map's; the original's index leads to",
        "su id no es de ningún mapa; el índice del original lleva a";
    check_one_way: "one way only: no way back from", "solo de ida: no hay vuelta desde";
    check_unreachable:
        "cannot be reached from the starting map",
        "no se llega desde el mapa inicial";
    check_arrival_in_wall: "you arrive inside a wall", "se llega dentro de una pared";
    no_such_exit: "the map has no such exit", "el mapa no tiene esa salida";
    connected: "Connected", "Conectado";
    new_map_failed: "Could not create the map", "No se pudo crear el mapa";
    new_map_created: "Map created", "Mapa creado";
    not_own_map:
        "Only the maps the target package added can be deleted or renamed",
        "Solo se pueden borrar o renombrar los mapas que añadió el paquete destino";
    map_is_referenced:
        "Paths lead to this map; change them first",
        "Hay caminos que llevan a este mapa; cámbialos antes";
    map_deleted: "Map deleted", "Mapa borrado";
    map_renamed: "Map renamed", "Mapa renombrado";

    view_map: "Map", "Mapa";
    view_world: "World", "Mundo";
    view_hint: "M: switch between the map and the world", "M: cambiar entre el mapa y el mundo";
    world_search_hint: "Search for a map (Enter centres it)", "Buscar un mapa (Intro lo centra)";
    world_exits: "Exits", "Salidas";
    world_script_warps: "Script warps", "Warps de script";
    world_areas: "Areas", "Zonas";
    world_all: "All", "Todas";
    world_none: "None", "Ninguna";
    world_relayout: "Re-arrange", "Reordenar";
    world_relayout_hint:
        "Forgets where you put the maps and places them again (always the same for the same \
         content)",
        "Olvida dónde pusiste los mapas y los coloca otra vez (siempre igual para el mismo \
         contenido)";
    world_checks: "Checks", "Comprobaciones";
    world_errors: "Errors", "Errores";
    world_warnings: "Warnings", "Avisos";
    world_notes: "Notes", "Notas";
    world_no_checks: "Nothing to report.", "Nada que señalar.";
    world_check_hint: "Click: centre the map in the graph", "Clic: centrar el mapa en el grafo";
    world_if: "if", "si";
    world_area: "Area", "Zona";
    world_node_hint:
        "Double click: open · drag: move · Shift+drag or right button to another map: connect",
        "Doble clic: abrir · arrastrar: mover · Mayús+arrastrar o botón derecho hasta otro mapa: \
         conectar";
    world_edge_hint:
        "Click: open the exit or the section in its editor",
        "Clic: abrir la salida o la sección en su editor";
    world_connect_title: "Connect maps", "Conectar mapas";
    world_connect_from: "Exit of", "Salida de";
    world_connect_to: "Arrives at", "Llega a";
    world_connect_back:
        "And the way back (that exit leads to the first one)",
        "Y la vuelta (esa salida lleva a la primera)";
    world_connect_help:
        "The open map's exit stays as an unsaved change; any other map's exit is written right \
         away as a patch in the target package.",
        "La salida del mapa abierto queda como cambio sin guardar; la de cualquier otro mapa se \
         escribe ya como parche en el paquete destino.";
    world_connect: "Connect", "Conectar";
    menu_maps: "Maps", "Mapas";
    new_map: "New map…", "Nuevo mapa…";
    rename_map: "Rename map…", "Renombrar mapa…";
    delete_map: "Delete map…", "Borrar mapa…";
    new_map_title: "New map", "Nuevo mapa";
    new_map_name: "Id", "Id";
    new_map_name_hint: "a-z, 0-9 and _", "a-z, 0-9 y _";
    new_map_title_field: "Name", "Nombre";
    new_map_title_hint: "The name that is shown", "El nombre que se muestra";
    new_map_area: "Area", "Zona";
    new_map_template: "Template", "Plantilla";
    new_map_copy: "Copy of a map", "Copia de un mapa";
    new_map_blank: "Blank", "En blanco";
    new_map_copy_images:
        "Copy its images into the package (otherwise it uses the original's)",
        "Copiar sus imágenes al paquete (si no, las usa del original)";
    new_map_keep_exits: "Keep its exits", "Conservar sus salidas";
    new_map_size: "Size (128 px tiles)", "Tamaño (fichas de 128 px)";
    new_map_image: "Background", "Fondo";
    new_map_image_none: "(generated grey squares)", "(cuadros grises generados)";
    new_map_pick_image: "Pick PNG…", "Elegir PNG…";
    new_map_connect: "Connect with", "Conectar con";
    new_map_connect_exit: "exit", "salida";
    new_map_own_exit: "through the new map's exit", "por la salida del nuevo mapa";
    new_map_create: "Create", "Crear";
    new_map_needs_target:
        "Pick a target package first (a mod or the team's package): the map is written there.",
        "Elige antes un paquete destino (un mod o el paquete del equipo): el mapa se escribe allí.";
    new_map_id_taken: "That id already exists", "Ese id ya existe";
    new_map_bad_name: "Only a-z, 0-9 and _ (1 to 64)", "Solo a-z, 0-9 y _ (1 a 64)";
    rename_map_title: "Rename map", "Renombrar mapa";
    delete_map_title: "Delete map", "Borrar mapa";
    delete_map_question:
        "Its files, its entry and its name are deleted from the target package. This cannot be \
         undone.",
        "Se borran sus ficheros, su entrada y su nombre del paquete destino. No se puede deshacer.";
    no_own_maps:
        "The target package has not added any maps.",
        "El paquete destino no ha añadido mapas.";
}
/// The counts under the world's tools.
pub fn world_stats(maps: usize, exits: usize, warps: usize) -> String {
    say!(
        format!("{maps} maps · {exits} exits · {warps} script warps"),
        format!("{maps} mapas · {exits} salidas · {warps} warps de script")
    )
}
