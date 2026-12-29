# Checks the levels, see Main.cpp. For whoever makes a level; the tests check all of them, too.
add_executable(LevelChecker
    Main.cpp
)
target_link_libraries(LevelChecker PRIVATE SmallCaliberCore)
set_target_properties(LevelChecker PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Tools # Not beside the game
)
small_caliber_set_compiler_options(LevelChecker)
