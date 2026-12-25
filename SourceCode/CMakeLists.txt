# --- Dependencies ------------------------------------------------------------
find_package(spdlog CONFIG REQUIRED)

# --- Generated sources -------------------------------------------------------
# The version lives only in project(... VERSION ...) of the root CMakeLists.txt. It is written into a .cpp and not
# into a header, so changing it recompiles one file.
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/Generated)
configure_file(Core/Version.cpp.in ${GENERATED_DIR}/Core/Version.cpp @ONLY)

# --- Library: all code of the game except the entry point --------------------
add_library(SmallCaliberCore STATIC
    Application/Application.cpp
    Application/Application.h

    Core/BuildConfiguration.h
    Core/Logging/Log.cpp
    Core/Logging/Log.h
    Core/Time/Clock.h
    Core/Time/FixedTimestep.cpp
    Core/Time/FixedTimestep.h
    Core/Time/FrameTimer.cpp
    Core/Time/FrameTimer.h
    Core/Version.h
    ${GENERATED_DIR}/Core/Version.cpp

    Platform/ExecutableDirectory.cpp
    Platform/ExecutableDirectory.h
)

target_include_directories(SmallCaliberCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SmallCaliberCore PRIVATE spdlog::spdlog)
small_caliber_set_compiler_options(SmallCaliberCore)

# --- Executable --------------------------------------------------------------
add_executable(SmallCaliber
    Main.cpp
)

target_link_libraries(SmallCaliber PRIVATE SmallCaliberCore)
small_caliber_set_compiler_options(SmallCaliber)
