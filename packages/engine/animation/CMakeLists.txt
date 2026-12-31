dwe_add_module(animation
    LAYER systems
    SOURCES
        src/AnimationClipSampling.cpp
        src/AnimationPlayer.cpp
        src/AnimationChibi.cpp
        src/chibi/ChibiDetect.cpp
        src/chibi/ChibiFit.cpp
        src/chibi/ChibiFloor.cpp
        src/chibi/ChibiMeasure.cpp
        src/chibi/ChibiNames.cpp
        src/chibi/ChibiOverrides.cpp
        src/chibi/ChibiPose.cpp
        src/chibi/ChibiProfile.cpp
        src/chibi/ChibiRestPose.cpp
        src/chibi/ChibiShape.cpp
        src/chibi/ChibiSkeleton.cpp
        src/chibi/ChibiYaml.cpp
        src/AnimationClipSynthesis.cpp
        src/FigureActing.cpp
        src/acting/Breath.cpp
        src/acting/Feet.cpp
        src/acting/Skeleton.cpp
        src/acting/SoftClips.cpp
        src/acting/Springs.cpp
        src/acting/Wishes.cpp
        src/player/ClipClock.cpp
        src/player/PoseFade.cpp
        src/player/SkinPose.cpp
        src/synthesis/SynthesisClip.cpp
        src/synthesis/SynthesisMotion.cpp
        src/synthesis/SynthesisProcedural.cpp
        src/synthesis/SynthesisRetarget.cpp
        src/synthesis/SynthesisSkeleton.cpp
    DEPS core assets)

# The tests check the game pack's character models against the extracted ones.
if(BUILD_TESTING)
    target_compile_definitions(dwe_animation_tests PRIVATE DWE_GAME_PACK_DIR="${PROJECT_SOURCE_DIR}/packages/content/packs/game")
endif()
