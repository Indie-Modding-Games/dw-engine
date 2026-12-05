find_package(yaml CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

dwe_add_module(core
    LAYER core
    SOURCES
        src/CoreLog.cpp
        src/CoreOriginalMath.cpp
        src/LogRing.cpp
        src/CoreSha1.cpp
        src/JsonSchema.cpp
        src/schema/SchemaChecker.cpp
        src/schema/SchemaCompiler.cpp
        src/schema/SchemaKeyword.cpp
        src/schema/SchemaReferences.cpp
        src/schema/SchemaScalars.cpp
        src/schema/SchemaTypes.cpp
        src/schema/ObjectKeywords.cpp
        src/schema/ArrayKeywords.cpp
        src/schema/NumberKeywords.cpp
        src/schema/StringKeywords.cpp
        src/schema/ValueKeywords.cpp
        src/pattern/SchemaPattern.cpp
        src/pattern/PatternCompiler.cpp
        src/pattern/PikeMachine.cpp
        src/pattern/RegexParser.cpp
        src/CoreYaml.cpp
        src/CoreNumberText.cpp
    PUBLIC_LIBS glm::glm
    PRIVATE_LIBS yaml)

if(ANDROID)
    target_sources(dwe_core PRIVATE src/android/logcat_sink.cpp)
    target_link_libraries(dwe_core PRIVATE log)
else()
    target_sources(dwe_core PRIVATE src/desktop/system_log_sinks.cpp)
endif()

# One GLM configuration for every module (see CoreMath.hpp): angles in radians and Vulkan's 0..1 clip depth.
target_compile_definitions(dwe_core PUBLIC GLM_FORCE_RADIANS GLM_FORCE_DEPTH_ZERO_TO_ONE)

# The tools hash whole disc images, hundreds of MB. Unoptimised, SHA-1 runs at about 6 MB/s (24 MB/s even written
# without any function call), so this file is optimised in debug builds too; it keeps its debug info and sanitizers.
set_source_files_properties(src/CoreSha1.cpp PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
