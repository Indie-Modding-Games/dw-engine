# The music synthesizer is one header from the repository's overlay port (vendors/vcpkg-ports/tinysoundfont).
find_path(TSF_INCLUDE_DIR tsf.h REQUIRED)

dwe_add_module(audio
    LAYER systems
    SOURCES
        src/Audio.cpp
        src/chip_reverb.cpp
        src/AudioClip.cpp
        src/EffectBank.cpp
        src/envelope.cpp
        src/mixer.cpp
        src/music_player.cpp
        src/null_output.cpp
        src/orders/MixControls.cpp
        src/orders/MusicHold.cpp
        src/orders/OrderSender.cpp
        src/sdl_output.cpp
        src/SoundFont.cpp
        src/tsf.cpp
        src/voice_player.cpp
        src/AudioWavOutput.cpp
        src/mix/BusGains.cpp
        src/voices/ClipCursor.cpp
        src/voices/VoiceBook.cpp
    DEPS core platform assets)

target_include_directories(dwe_audio SYSTEM PRIVATE ${TSF_INCLUDE_DIR})
# The synthesizer reads SoundFonts from memory only, so it needs no file functions.
target_compile_definitions(dwe_audio PRIVATE TSF_NO_STDIO)
dwe_unity_exclude("defines TSF_IMPLEMENTATION, which must not reach the sources after it" src/tsf.cpp)

if(BUILD_TESTING)
    # The SoundFont tests load the media files of the assets tests.
    target_include_directories(dwe_audio_tests PRIVATE ${PROJECT_SOURCE_DIR}/packages/engine/assets/tests)
endif()
