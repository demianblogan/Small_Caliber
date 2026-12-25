# --- Dependencies ------------------------------------------------------------
find_package(glm CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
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

    Input/Binding.h
    Input/InputDevices.cpp
    Input/InputDevices.h
    Input/Key.h
    Input/Keyboard.cpp
    Input/Keyboard.h
    Input/Mouse.cpp
    Input/Mouse.h
    Input/TankControls.cpp
    Input/TankControls.h

    Platform/ErrorDialog.cpp
    Platform/ErrorDialog.h
    Platform/ExecutableDirectory.cpp
    Platform/ExecutableDirectory.h
    Platform/SDLLibrary.cpp
    Platform/SDLLibrary.h
    Platform/Window.cpp
    Platform/Window.h
)

target_include_directories(SmallCaliberCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SmallCaliberCore
    PUBLIC
        glm::glm
    PRIVATE
        SDL3::SDL3
        spdlog::spdlog
)
small_caliber_set_compiler_options(SmallCaliberCore)

# --- Executable --------------------------------------------------------------
add_executable(SmallCaliber
    Main.cpp
)

target_link_libraries(SmallCaliber PRIVATE SmallCaliberCore)
small_caliber_set_compiler_options(SmallCaliber)

# Release opens no console beside the game. Such a program would start in WinMain() instead of main(), which the linker
# option changes back.
set_target_properties(SmallCaliber PROPERTIES WIN32_EXECUTABLE $<CONFIG:Release>)
target_link_options(SmallCaliber PRIVATE /ENTRY:mainCRTStartup)
