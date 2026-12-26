dwe_add_module(coop
    LAYER game
    SOURCES
        src/CoopBattle.cpp
        src/CoopBattleAsks.cpp
        src/CoopBattleGuests.cpp
        src/CoopAuthority.cpp
        src/CoopPlayerRegistry.cpp
        src/CoopProfileTransfer.cpp
        src/CoopLink.cpp
        src/CoopLinkSeat.cpp
        src/CoopMapLead.cpp
        src/CoopSpecies.cpp
        src/CoopSyncWatch.cpp
        src/CoopSyncDivergences.cpp
        src/CoopWorldState.cpp
        src/CoopTrade.cpp
        src/CoopTradeParty.cpp
        src/CoopTrainingSession.cpp
        src/CoopDuel.cpp
    DEPS core net protocol)
