find_package(EnTT CONFIG REQUIRED)

dwe_add_module(scene
    LAYER systems
    SOURCES
        src/SceneComponents.cpp
        src/SceneWorld.cpp
    DEPS core
    PUBLIC_LIBS EnTT::EnTT)
