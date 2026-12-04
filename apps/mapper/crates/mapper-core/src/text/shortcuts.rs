//! The keyboard shortcuts the help lists.

use super::*;

/// The keyboard shortcuts, as the help shows them: the keys and what they do.
pub fn shortcut_list() -> Vec<(&'static str, &'static str)> {
    SHORTCUTS
        .iter()
        .map(|shortcut| {
            (
                pick(shortcut.keys.0, shortcut.keys.1),
                pick(shortcut.does.0, shortcut.does.1),
            )
        })
        .collect()
}

/// A shortcut's keys and what it does, each as (English, Spanish).
struct Shortcut {
    keys: (&'static str, &'static str),
    does: (&'static str, &'static str),
}
const SHORTCUTS: [Shortcut; 30] = [
    Shortcut {
        keys: ("Ctrl+S", "Ctrl+S"),
        does: ("Save (patch)", "Guardar (parche)"),
    },
    Shortcut {
        keys: ("Ctrl+Q", "Ctrl+Q"),
        does: ("Quit", "Salir"),
    },
    Shortcut {
        keys: ("M", "M"),
        does: (
            "Switch between the map and the world",
            "Cambiar entre el mapa y el mundo",
        ),
    },
    Shortcut {
        keys: ("+ / -", "+ / -"),
        does: ("Zoom in / out", "Acercar / alejar"),
    },
    Shortcut {
        keys: ("Home", "Inicio"),
        does: ("Fit the map", "Encuadrar el mapa"),
    },
    Shortcut {
        keys: ("N", "N"),
        does: (
            "Next time of day (background)",
            "Siguiente hora del día (fondo)",
        ),
    },
    Shortcut {
        keys: ("Ctrl+G", "Ctrl+G"),
        does: (
            "Go where the selected exit leads",
            "Ir adonde lleva la salida seleccionada",
        ),
    },
    Shortcut {
        keys: ("Ctrl+D", "Ctrl+D"),
        does: (
            "Add an NPC under the cursor",
            "Añadir un NPC bajo el cursor",
        ),
    },
    Shortcut {
        keys: ("World: Shift+drag", "Mundo: Mayús+arrastrar"),
        does: (
            "From one map to another: connect their exits",
            "De un mapa a otro: conectar sus salidas",
        ),
    },
    Shortcut {
        keys: ("Ctrl+Z", "Ctrl+Z"),
        does: ("Undo", "Deshacer"),
    },
    Shortcut {
        keys: ("Ctrl+Y / Ctrl+Shift+Z", "Ctrl+Y / Ctrl+Mayús+Z"),
        does: ("Redo", "Rehacer"),
    },
    Shortcut {
        keys: ("Ctrl+F", "Ctrl+F"),
        does: ("Search for a map in the list", "Buscar un mapa en la lista"),
    },
    Shortcut {
        keys: ("V", "V"),
        does: ("Select", "Seleccionar"),
    },
    Shortcut {
        keys: ("B", "B"),
        does: ("Brush", "Pincel"),
    },
    Shortcut {
        keys: ("R", "R"),
        does: ("Rectangle", "Rectángulo"),
    },
    Shortcut {
        keys: ("F", "F"),
        does: ("Fill", "Relleno"),
    },
    Shortcut {
        keys: ("I", "I"),
        does: (
            "Eyedropper (or Alt+click with a paint tool)",
            "Cuentagotas (o Alt+clic con una herramienta de pintar)",
        ),
    },
    Shortcut {
        keys: ("[ / ]", "[ / ]"),
        does: ("Smaller / larger brush", "Pincel más pequeño / más grande"),
    },
    Shortcut {
        keys: ("X", "X"),
        does: ("Value: wall / free", "Valor: pared / libre"),
    },
    Shortcut {
        keys: ("Q / E", "Q / E"),
        does: (
            "Rotate the selection 45° to one side / the other",
            "Girar la selección 45° a un lado / al otro",
        ),
    },
    Shortcut {
        keys: ("Del", "Supr"),
        does: (
            "Remove the selected waypoint",
            "Quitar el punto de ruta seleccionado",
        ),
    },
    Shortcut {
        keys: ("W", "W"),
        does: (
            "Add a waypoint to the selected NPC under the cursor",
            "Añadir un punto de ruta al NPC seleccionado bajo el cursor",
        ),
    },
    Shortcut {
        keys: ("C", "C"),
        does: (
            "Centre the view on the selection",
            "Centrar la vista en la selección",
        ),
    },
    Shortcut {
        keys: ("Esc", "Esc"),
        does: ("Deselect", "Deseleccionar"),
    },
    Shortcut {
        keys: ("1 … 9, 0", "1 … 9, 0"),
        does: LAYER_KEYS_HINT,
    },
    Shortcut {
        keys: ("Alt+0 … Alt+9", "Alt+0 … Alt+9"),
        does: (
            "Select the exit with that number and centre it",
            "Seleccionar la salida de ese número y centrarla",
        ),
    },
    Shortcut {
        keys: ("PgUp / PgDn", "RePág / AvPág"),
        does: (
            "Previous / next map in the list",
            "Mapa anterior / siguiente de la lista",
        ),
    },
    Shortcut {
        keys: ("Ctrl+click", "Ctrl+clic"),
        does: ("Go where the exit leads", "Ir adonde lleva la salida"),
    },
    Shortcut {
        keys: ("Shift+drag", "Mayús+arrastrar"),
        does: (
            "Face the selection towards the cursor",
            "Orientar la selección hacia el cursor",
        ),
    },
    Shortcut {
        keys: ("Click on an event", "Clic en un evento"),
        does: (
            "With the Events layer and Select: opens its section",
            "Con la capa Eventos y Seleccionar: abre su sección",
        ),
    },
];
/// What the number keys do, as the help and the layer bar say it: (English, Spanish).
const LAYER_KEYS_HINT: (&str, &str) = (
    "Show or hide a layer: 1 walls, 2 triggers, 3 exits, 4 NPCs, 5 waypoints, 6 doors, 7 \
         toilet, 8 grid, 9 game, 0 events",
    "Mostrar u ocultar una capa: 1 paredes, 2 disparadores, 3 salidas, 4 NPC, 5 puntos de \
         ruta, 6 puertas, 7 baño, 8 rejilla, 9 juego, 0 eventos",
);
pub fn layer_keys_hint() -> &'static str {
    pick(LAYER_KEYS_HINT.0, LAYER_KEYS_HINT.1)
}
