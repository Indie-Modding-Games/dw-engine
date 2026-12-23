find_package(lodepng CONFIG REQUIRED)
# The Lua emitter's tests run the modules it writes.
find_package(Lua REQUIRED)

dwe_add_module(formats
    LAYER base
    SOURCES
        src/audio/AudioAdpcm.cpp
        src/audio/AudioEnvelope.cpp
        src/audio/AudioMidi.cpp
        src/audio/AudioSeq.cpp
        src/audio/AudioSf2.cpp
        src/audio/AudioVab.cpp
        src/audio/AudioVabSf2.cpp
        src/audio/AudioVhb.cpp
        src/audio/AudioWav.cpp
        src/disc/DiscBoot.cpp
        src/disc/CueSheet.cpp
        src/disc/DiscImage.cpp
        src/disc/DiscFileTable.cpp
        src/disc/DiscIso9660.cpp
        src/disc/DiscKnownReleases.cpp
        src/disc/DiscSector.cpp
        src/drv/DriveArchive.cpp
        src/duel/DuelCards.cpp
        src/duel/DuelTables.cpp
        src/effect/EfeAnalysis.cpp
        src/effect/EfeDataCollector.cpp
        src/effect/EffectEfeFile.cpp
        src/effect/EffectEfeScript.cpp
        src/effect/efe_subops.cpp
        src/effect/EfeDataYaml.cpp
        src/effect/EfeInstructionYaml.cpp
        src/effect/EffectEfeYaml.cpp
        src/exe/ExePsxExe.cpp
        src/exe/ConstantSwitch.cpp
        src/exe/ExecutableLayout.cpp
        src/exe/ExeItemEffects.cpp
        src/exe/MusicCode.cpp
        src/exe/MemoryImage.cpp
        src/exe/ExeOverlay.cpp
        src/exe/ExeOverlayTables.cpp
        src/exe/OverlayLayouts.cpp
        src/exe/OverlayTableReads.cpp
        src/exe/ExeOverlayYaml.cpp
        src/exe/ExeTables.cpp
        src/exe/ExecutableTablesRead.cpp
        src/exe/TablesYaml.cpp
        src/exe/SpeciesTablesYaml.cpp
        src/exe/ItemTablesYaml.cpp
        src/exe/EvolutionTablesYaml.cpp
        src/exe/WorldTablesYaml.cpp
        src/image/ImagePng.cpp
        src/image/ImageTim.cpp
        src/image/ImageTimPacks.cpp
        src/map/MapFile.cpp
        src/map/MapYaml.cpp
        src/map/TfsFile.cpp
        src/model/AnimationMomentum.cpp
        src/model/ModelAnimation.cpp
        src/model/GltfAnimation.cpp
        src/model/GltfDocument.cpp
        src/model/GltfGlbWriter.cpp
        src/model/GltfMath.cpp
        src/model/GltfMesh.cpp
        src/model/ModelGltf.cpp
        src/model/ModelMmd.cpp
        src/model/ModelSkeleton.cpp
        src/model/ModelTmd.cpp
        src/script/ScriptControlFlow.cpp
        src/script/ScriptDisassembly.cpp
        src/script/ScriptInstructionDecoder.cpp
        src/script/ScriptOpcodes.cpp
        src/script/dominance.cpp
        src/script/ScriptGuardedWalk.cpp
        src/script/StatementSteps.cpp
        src/script/WalkBudget.cpp
        src/script/WalkPaths.cpp
        src/script/WalkReports.cpp
        src/script/WalkTriggers.cpp
        src/script/RoutineWrites.cpp
        src/script/ScriptLuaEmitter.cpp
        src/script/LuaEmitConditions.cpp
        src/script/LuaEmitInstructions.cpp
        src/script/LuaEmitStatements.cpp
        src/script/LuaEmitText.cpp
        src/script/ScriptLuaReader.cpp
        src/script/LuaCallWriter.cpp
        src/script/LuaConditionSplitter.cpp
        src/script/LuaConditions.cpp
        src/script/LuaExpressionParser.cpp
        src/script/LuaFlowLifter.cpp
        src/script/LuaLexer.cpp
        src/script/LuaLifter.cpp
        src/script/LuaListingBuilder.cpp
        src/script/LuaParser.cpp
        src/script/LuaPatchBodies.cpp
        src/script/LuaPatchComposer.cpp
        src/script/LuaPatchReader.cpp
        src/script/LuaStatementLifter.cpp
        src/script/LuaStoryCalls.cpp
        src/script/LuaValues.cpp
        src/script/ScriptStoryApiNames.cpp
        src/script/ScriptMapChanges.cpp
        src/script/NewGameStats.cpp
        src/script/RoutineLoops.cpp
        src/script/routine_graph.cpp
        src/script/ScriptScnFile.cpp
        src/script/ListingOperands.cpp
        src/script/ScriptListing.cpp
        src/script/ScriptWarps.cpp
        src/script/MapHeadSpawns.cpp
        src/script/NewGameTriggers.cpp
        src/script/WarpWalk.cpp
        src/script/WarpYaml.cpp
        src/script/ScriptYaml.cpp
        src/script/StructureStatistics.cpp
        src/script/ScriptStructuring.cpp
        src/script/RoutineBlocks.cpp
        src/script/RoutineEntries.cpp
        src/script/RoutineStructurer.cpp
        src/script/RoutineTails.cpp
        src/text/TextCharset.cpp
        src/text/TextFont.cpp
        src/text/TextGameText.cpp
        src/text/TextTagSyntax.cpp
        src/text/StringManifest.cpp
        src/video/MdecVlc.cpp
        src/video/VideoMdec.cpp
        src/video/VideoMdecBitstream.cpp
        src/video/VideoMediaFiles.cpp
        src/video/VideoMovie.cpp
        src/video/VideoRestore.cpp
        src/video/VideoStr.cpp
        src/video/VideoXaAdpcm.cpp
    DEPS core
    PRIVATE_LIBS lodepng dwe_cgltf
    TEST_LIBS lodepng dwe_cgltf ${LUA_LIBRARIES})

if(TARGET dwe_formats_tests)
    target_include_directories(dwe_formats_tests SYSTEM PRIVATE ${LUA_INCLUDE_DIR})
endif()

# lodepng compresses every image dwx writes, and its debug build is three times slower; nobody steps into it, so
# debug builds link its release build. Not on Windows, where debug and release code use different C runtimes.
if(NOT WIN32)
    set_target_properties(lodepng PROPERTIES MAP_IMPORTED_CONFIG_DEBUG Release)
endif()

# dwx decodes and cleans up every frame of the movies, about 13 000 of them, and the unoptimised MDEC decoder and
# filters take minutes for that, so these files are optimised in debug builds too; they keep their debug info and
# sanitizers.
set_source_files_properties(src/video/MdecVlc.cpp src/video/VideoMdec.cpp src/video/VideoMdecBitstream.cpp
    src/video/VideoRestore.cpp PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")

# The tests check the YAML documents against the JSON Schemas of packages/content/schemas.
if(TARGET dwe_formats_tests)
    target_compile_definitions(dwe_formats_tests PRIVATE DWE_SCHEMA_DIR="${PROJECT_SOURCE_DIR}/packages/content/schemas")
endif()
