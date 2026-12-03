# The routes of the UI commands (D6): each controller declares its table next to it and the composition root adds it to
# the CommandRouter. Generic: the command ids come from the game's UI contract (packages/ui_contract).
dwe_add_module(routing
    LAYER services
    SOURCES src/CommandRouter.cpp
    DEPS core ui)
