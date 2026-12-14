dwe_add_module(collections
    LAYER game
    SOURCES
        src/medals/MedalAward.cpp
        src/medals/MedalAwardYaml.cpp
        src/cups/CupNames.cpp
        src/cups/CupEntry.cpp
        src/cups/CupDefinitionYaml.cpp
        src/cups/CupList.cpp
        src/cups/CupEntryCheck.cpp
        src/cups/CurlingCupRun.cpp
    DEPS core assets)
