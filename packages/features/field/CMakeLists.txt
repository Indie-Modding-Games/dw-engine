# The field's ports: what the other features read of it (FieldQueries), how they drive its characters
# (FieldActorsPort) and move the player between maps (FieldWarpsPort), its clock, and a fake for their
# tests (src/testing/FakeFieldQueries.hpp). The scene behind them is packages/field_scene.
dwe_add_module(field_feature
    LAYER features
    SOURCES
        src/FieldQueries.cpp
    DEPS core assets scene field
    NESTED_TESTS)
