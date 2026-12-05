dwe_add_module(versus
    LAYER game
    SOURCES
        src/VersusHandshake.cpp
        src/VersusLink.cpp
        src/VersusLockstep.cpp
        src/VersusNetwork.cpp
        src/VersusRounds.cpp
        src/VersusSeries.cpp
        src/VersusWire.cpp
    DEPS core assets net protocol)
