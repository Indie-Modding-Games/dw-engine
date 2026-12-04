# One species, one folder (D10): reads and checks the species folders, shows the installed ones to the virtual file
# system as packs while the central tables last, and gathers them in a catalog with their evolution edges.
dwe_add_module(species
    LAYER systems
    SOURCES
        src/SpeciesCatalog.cpp
        src/SpeciesFolder.cpp
        src/SpeciesId.cpp
        src/SpeciesLoadReport.cpp
        src/SpeciesPacks.cpp
        src/catalog/EvolutionEdges.cpp
        src/folder/EdgesYaml.cpp
        src/folder/SpeciesYaml.cpp
        src/packs/LoadOrder.cpp
        src/packs/PackTables.cpp
    DEPS core assets)
