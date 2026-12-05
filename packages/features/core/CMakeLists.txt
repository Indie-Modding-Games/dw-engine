# What the game's features share that is not a game system: for now the player's own images, the pack the
# launcher fills in the user's data folder and the game mounts (apps/docs/guides/custom-images.md).
dwe_add_module(core_feature
    LAYER features
    SOURCES
        src/CustomImages.cpp
    DEPS core localization
    NESTED_TESTS)
