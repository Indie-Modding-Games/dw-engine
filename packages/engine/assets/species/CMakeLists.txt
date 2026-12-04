# One species, one folder (D10): reads and checks the species folders, shows the installed ones to the virtual file
# system as packs while the central tables last, and gathers them in a catalog with their evolution edges.
dwe_add_module(species
    LAYER systems
    SOURCES
        src/CatalogCache.cpp
        src/CatalogPack.cpp
        src/OriginalIndex.cpp
        src/SpeciesCatalog.cpp
        src/SpeciesFolder.cpp
        src/SpeciesId.cpp
        src/SpeciesLoadReport.cpp
        src/SpeciesPacks.cpp
        src/catalog/EvolutionEdges.cpp
        src/catalog/SpeciesFiles.cpp
        src/chart/ChartLayout.cpp
        src/folder/EdgesYaml.cpp
        src/folder/SpeciesYaml.cpp
        src/original/TableJoin.cpp
        src/original/TableSplit.cpp
        src/packs/LoadOrder.cpp
        src/packs/PackTables.cpp
    DEPS core assets)

# The tests check the sample species against the schemas.
if(TARGET dwe_species_tests)
    target_compile_definitions(dwe_species_tests PRIVATE DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas"
                                                         DWE_SPECIES_EXAMPLES="${PROJECT_SOURCE_DIR}/packages/content/examples/species")
endif()
