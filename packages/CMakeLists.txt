# The libraries, in dependency order: a module is declared before its users (packages/tooling/cmake/DweModule.cmake).
# The build wrappers for external libraries are in vendors/, added before this folder.
add_subdirectory(engine)
add_subdirectory(protocol)
add_subdirectory(game)
add_subdirectory(${DWE_EXTRACTOR_DIR}/formats formats)
add_subdirectory(content)
add_subdirectory(session)
add_subdirectory(screens)
add_subdirectory(ui_backend)
add_subdirectory(ui_contract)
add_subdirectory(features)
add_subdirectory(field_scene)
