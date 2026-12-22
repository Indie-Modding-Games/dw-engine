find_package(Lua REQUIRED)
find_package(sol2 CONFIG REQUIRED)

# The host's answers to a UI backend's queries and actions: the UI API's scripts (ui/api/*.lua of the
# game pack), the ones the classic UI's documents run, in a script VM of the host's.
dwe_add_module(ui_answers
    LAYER services
    SOURCES src/reading/AnswerReader.cpp src/ScriptAnswers.cpp
    DEPS ui script
    PRIVATE_LIBS sol2::sol2 ${LUA_LIBRARIES})

target_include_directories(dwe_ui_answers SYSTEM PRIVATE ${LUA_INCLUDE_DIR})
target_compile_definitions(dwe_ui_answers PRIVATE SOL_ALL_SAFETIES_ON=1 SOL_NO_EXCEPTIONS=1)
