dwe_add_module(input_touch
    LAYER systems
    NESTED_TESTS
    SOURCES
        src/scroll/fling_scroller.cpp
    DEPS core platform input)
