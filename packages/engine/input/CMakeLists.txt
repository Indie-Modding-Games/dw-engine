dwe_add_module(input
    LAYER systems
    SOURCES
        src/ActionMap.cpp
        src/default_action_map.cpp
        src/event_visitor.cpp
        src/InputState.cpp
        src/InputDevices.cpp
        src/state/TickPresses.cpp
    DEPS core platform input_keyboard_mouse input_gamepad)
