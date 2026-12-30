find_package(lodepng CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
find_package(Opus CONFIG REQUIRED)
find_package(Ktx CONFIG REQUIRED)
find_package(WebP CONFIG REQUIRED)

dwe_add_module(assets
    LAYER systems
    SOURCES
        src/AssetId.cpp
        src/ContentId.cpp
        src/TableComposition.cpp
        src/AssetsTableKinds.cpp
        src/TableHandle.cpp
        src/EntryClass.cpp
        src/PackManifest.cpp
        src/LocalizedText.cpp
        src/AssetsLuaApi.cpp
        src/FileSystem.cpp
        src/ListedFileSystem.cpp
        src/VirtualFileSystem.cpp
        src/AssetsPak.cpp
        src/pak/PakCodec.cpp
        src/pak/PakLayout.cpp
        src/pak/PakEntryReader.cpp
        src/pak/PakWriter.cpp
        src/MountedPacks.cpp
        src/species/CatalogCache.cpp
        src/species/AssetsSpeciesFiles.cpp
        src/species/AssetsSpeciesTablesPack.cpp
        src/species/TableJoin.cpp
        src/species/TableSplit.cpp
        src/AssetsImage.cpp
        src/AssetsWebp.cpp
        src/AssetsModel.cpp
        src/ModelData.cpp
        src/model/GltfFields.cpp
        src/model/ModelReader.cpp
        src/model/ModelMaterials.cpp
        src/model/ModelPrimitives.cpp
        src/model/ModelClips.cpp
        src/AssetsMediaHeaders.cpp
        src/AssetsContentCheck.cpp
        src/TextTable.cpp
        src/text/TextKeys.cpp
        src/text/TranslationCheck.cpp
        src/text/SourcesLock.cpp
        src/ogg.cpp
        src/AssetsSound.cpp
        src/AssetsSpeciesSounds.cpp
        src/SoundBank.cpp
        src/EffectScript.cpp
        src/effect/EffectYaml.cpp
        src/effect/EffectInstructionReader.cpp
        src/effect/EffectDataWriter.cpp
        src/AssetsMusic.cpp
        src/AssetsTexture.cpp
        src/YamlReader.cpp
        src/MapDocument.cpp
        src/MapDocumentReader.cpp
        src/MapLayersReader.cpp
        src/MapLayerImages.cpp
        src/MapFallFoot.cpp
        src/map/MapLayersValues.cpp
        src/map/MapLayersPieces.cpp
        src/map/MapWaterReader.cpp
        src/map/MapFlowsReader.cpp
        src/map/MapJetsReader.cpp
        src/map/MapGritReader.cpp
        src/map/MapInsectsReader.cpp
        src/map/MapLayerChecks.cpp
        src/map/MapLayerGround.cpp
        src/map/MapLayerHalving.cpp
        src/MapCollisionYaml.cpp
        src/AssetsMapPatch.cpp
        src/AssetsAmbience.cpp
        src/AssetsMapAmbience.cpp
        src/map/MapDoorTurns.cpp
        src/map/MapFigures.cpp
        src/map/MapFiguresOf.cpp
        src/map/MapPatchObjects.cpp
        src/MapTable.cpp
        src/AssetsMapWarps.cpp
        src/DigimonTable.cpp
        src/SpeciesEffects.cpp
        src/RaiseTable.cpp
        src/ItemTable.cpp
        src/CardTable.cpp
        src/MedalTable.cpp
        src/FishingTable.cpp
        src/ItemEffectTable.cpp
        src/AssetsNewGameStats.cpp
        src/NewGameStory.cpp
        src/ShopTable.cpp
        src/IndexedImage.cpp
        src/MapImages.cpp
        src/MapTexturePage.cpp
        src/MapSpriteSheet.cpp
        src/AssetsPngOnlyImages.cpp
        src/PalettedImage.cpp
        src/AssetsImageReplacement.cpp
        src/AssetsImagePalettes.cpp
        src/CharacterModel.cpp
        src/AssetsPartnerClips.cpp
        src/game_table_document.cpp
        src/MoveTable.cpp
        src/EvolutionTable.cpp
        src/EvolutionChart.cpp
        src/DevAssetSources.cpp
        src/DevPackSelection.cpp
    DEPS core
    PRIVATE_LIBS lodepng dwe_cgltf zstd::libzstd Opus::opus KTX::ktx WebP::webpdecoder
    TEST_LIBS lodepng Opus::opus KTX::ktx WebP::webp)

# The tests read the maps the editor writes (dwe-map's tests/written.rs makes them) from the source tree.
if(TARGET dwe_assets_tests)
    target_link_libraries(dwe_assets_tests PRIVATE dwe_test_packs)
    target_compile_definitions(dwe_assets_tests
        PRIVATE DWE_MAPPER_WRITTEN="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/written_maps")
endif()

# The content check decodes every image of a pack; as in formats, debug builds link lodepng's release build, three
# times faster. Not on Windows, where debug and release code use different C runtimes.
if(NOT WIN32)
    set_target_properties(lodepng PROPERTIES MAP_IMPORTED_CONFIG_DEBUG Release)
endif()
