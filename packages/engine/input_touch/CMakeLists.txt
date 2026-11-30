dwe_add_module(input_touch
    LAYER systems
    NESTED_TESTS
    SOURCES
        src/controls/control_visibility.cpp
        src/controls/hub_fan.cpp
        src/controls/idle_fade.cpp
        src/controls/menu_action_buttons.cpp
        src/controls/touch_controls.cpp
        src/controls/touch_layout.cpp
        src/controls/virtual_stick.cpp
        src/ds/ds_format.cpp
        src/report_chord/report_chord.cpp
        src/scroll/fling_scroller.cpp
    DEPS core platform input)
