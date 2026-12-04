# The network messages: netplay.yaml, turned by packages/tooling/codegen/netplay.py into each protocol's structs,
# codec and test samples at build time.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(schema ${CMAKE_CURRENT_SOURCE_DIR}/netplay.yaml)
set(generator_dir ${PROJECT_SOURCE_DIR}/packages/tooling/codegen)
set(generated_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(generator ${generator_dir}/netplay.py ${generator_dir}/netplay_schema.py ${generator_dir}/schema_yaml.py
    ${generator_dir}/netplay_cpp.py ${generator_dir}/netplay_codec.py ${generator_dir}/netplay_samples.py)
foreach(protocol IN ITEMS coop versus)
    string(SUBSTRING ${protocol} 0 1 head)
    string(TOUPPER ${head} head)
    string(SUBSTRING ${protocol} 1 -1 tail)
    set(stem ${generated_dir}/${head}${tail}Messages)
    add_custom_command(
        OUTPUT ${stem}.hpp ${stem}Codec.cpp ${stem}Samples.hpp ${stem}Samples.cpp
        COMMAND Python3::Interpreter -B ${generator_dir}/netplay.py cpp --schema ${schema} --protocol ${protocol}
            --out ${generated_dir}
        DEPENDS ${schema} ${generator}
        COMMENT "Generating the ${protocol} messages from netplay.yaml"
        VERBATIM)
    list(APPEND generated_sources ${stem}.hpp ${stem}Codec.cpp)
    list(APPEND sample_sources ${stem}Samples.hpp ${stem}Samples.cpp)
endforeach()

dwe_add_module(protocol
    LAYER services
    SOURCES
        src/codec/CodecSupport.cpp
        src/codec/MessageValidation.cpp
        src/codec/MotionPacking.cpp
        ${generated_sources}
    DEPS core net
    NESTED_TESTS)
target_include_directories(dwe_protocol PUBLIC ${generated_dir})
if(TARGET dwe_protocol_tests)
    target_sources(dwe_protocol_tests PRIVATE ${sample_sources})
    target_compile_definitions(dwe_protocol_tests
        PRIVATE DWE_PROTOCOL_GOLDENS="${CMAKE_CURRENT_SOURCE_DIR}/tests/codec/goldens")
endif()

if(BUILD_TESTING AND NOT WIN32)
    add_test(NAME "protocol: the generator reads netplay.yaml and writes C++ and TypeScript"
        COMMAND Python3::Interpreter -B -m unittest -v test_netplay
        WORKING_DIRECTORY ${generator_dir}/tests)
    add_test(NAME "protocol: the signaling server's room list is the one netplay.yaml generates"
        COMMAND Python3::Interpreter -B ${generator_dir}/netplay.py ts --schema ${schema} --check)
    dwe_label_tests("protocol: the generator reads netplay.yaml and writes C++ and TypeScript"
        "protocol: the signaling server's room list is the one netplay.yaml generates")
endif()
