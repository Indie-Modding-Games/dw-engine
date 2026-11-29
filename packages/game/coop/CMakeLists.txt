dwe_add_module(coop
    LAYER game
    SOURCES
        src/battle.cpp
        src/authority.cpp
        src/profile_transfer.cpp
        src/link.cpp
        src/map_lead.cpp
        src/protocol.cpp
        src/sync_watch.cpp
        src/world_state.cpp
        src/trade.cpp
        src/training_session.cpp
        src/duel.cpp
    DEPS core net)
