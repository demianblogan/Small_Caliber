# Compares the pictures of two builds, see Main.cpp. For changes that make the game faster and must not make it uglier.
add_executable(PictureComparer
    Main.cpp
)
target_link_libraries(PictureComparer PRIVATE SmallCaliberCore)
set_target_properties(PictureComparer PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Tools # Not beside the game
)
small_caliber_set_compiler_options(PictureComparer)
