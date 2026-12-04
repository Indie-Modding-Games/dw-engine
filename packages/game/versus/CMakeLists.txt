dwe_add_module(versus
    LAYER game
    SOURCES
        src/VersusLink.cpp
        src/VersusNetwork.cpp
        src/VersusSeries.cpp
    DEPS core assets net protocol)
