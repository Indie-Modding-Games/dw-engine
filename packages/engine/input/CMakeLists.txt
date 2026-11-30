dwe_add_module(input
    LAYER systems
    SOURCES
        src/action_map.cpp
        src/default_action_map.cpp
        src/event_visitor.cpp
        src/input_state.cpp
    DEPS core platform input_keyboard_mouse input_gamepad)
