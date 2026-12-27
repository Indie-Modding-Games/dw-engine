dwe_add_module(input_touch
    LAYER systems
    NESTED_TESTS
    SOURCES
        src/controls/control_visibility.cpp
        src/controls/HubFan.cpp
        src/controls/IdleFade.cpp
        src/controls/ScreenTap.cpp
        src/controls/TouchMenuActionButtons.cpp
        src/controls/TouchControls.cpp
        src/controls/TouchLayout.cpp
        src/controls/TouchPresses.cpp
        src/controls/touch_layout.cpp
        src/controls/TouchLayoutTweaks.cpp
        src/controls/VirtualStick.cpp
        src/ds/TouchDsFormat.cpp
        src/report_chord/ReportChord.cpp
        src/scroll/FlingScroller.cpp
    DEPS core platform input)
