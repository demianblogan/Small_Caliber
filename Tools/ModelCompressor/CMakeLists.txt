# A program of the build and not of the game, see Main.cpp. It uses the optimized library also in Debug: without optimization
# the compression would take many minutes. All parts of a program need the same runtime, so it gets that of Release too, and
# compiles the few files that it shares with the game itself.
set(CMAKE_MAP_IMPORTED_CONFIG_DEBUG Release)
find_package(directxtex CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Stb REQUIRED)

add_executable(ModelCompressor
    Main.cpp
    ${PROJECT_SOURCE_DIR}/SourceCode/Core/Files/BinaryFile.cpp
    ${PROJECT_SOURCE_DIR}/SourceCode/Core/Files/Path.cpp
    ${PROJECT_SOURCE_DIR}/SourceCode/Renderer/ImageData.cpp
)
target_include_directories(ModelCompressor PRIVATE ${PROJECT_SOURCE_DIR}/SourceCode ${Stb_INCLUDE_DIR})
target_link_libraries(ModelCompressor PRIVATE
    Microsoft::DirectXTex
    nlohmann_json::nlohmann_json
)
set_target_properties(ModelCompressor PROPERTIES
    MSVC_RUNTIME_LIBRARY MultiThreadedDLL
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Tools # Not beside the game
)
small_caliber_set_compiler_options(ModelCompressor)
