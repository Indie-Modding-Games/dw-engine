# The pieces the composition root joins the features with (D1): optional ports, the tick phases, the domain events,
# the screen stack and the run-time registry of mods and addons. Generic: no game knowledge.
dwe_add_module(modules
    LAYER services
    SOURCES
        src/DynamicRegistry.cpp
        src/EventBus.cpp
        src/LoadReport.cpp
        src/ReferenceFallback.cpp
        src/ScreenStack.cpp
        src/TickScheduler.cpp
    DEPS core input)
