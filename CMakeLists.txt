cmake_minimum_required(VERSION 3.31)

project(SmallCaliber
    VERSION 0.6.0
    DESCRIPTION "A top-down 3D tank action game inspired by Tank-O-Box"
    LANGUAGES CXX
)

if(NOT MSVC)
    message(FATAL_ERROR "Small Caliber supports only MSVC (Visual Studio) on Windows.")
endif()

# --- Language standard -------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # No C++20 modules in the project: skip the search for them

# --- Output folders ----------------------------------------------------------
# All executables go to one place: Build/<preset>/Binaries/<configuration>/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Binaries)

# --- Project-wide settings ---------------------------------------------------
include(CMake/CompilerOptions.cmake)
include(CMake/PrecompiledHeaders.cmake)
include(CMake/Shaders.cmake)
include(CMake/FSR.cmake)
include(CMake/DLSS.cmake)

# Added to the version the game shows while that version is being made ("0.1.0-dev"). Emptied for the release.
set(SMALL_CALIBER_VERSION_SUFFIX "-dev")

# Sends the times of the game to the viewer of the profiler Tracy. Never on in what players receive: the game would listen for
# connections. The preset windows-msvc-profiler turns it on.
option(SMALL_CALIBER_PROFILER "Build with the profiler Tracy" OFF)

# --- Targets -----------------------------------------------------------------
add_subdirectory(Tools/AssetCompressor) # Before the game, which uses it for its assets
add_subdirectory(SourceCode)
# After the game, whose code they use.
add_subdirectory(Tools/LevelChecker)
add_subdirectory(Tools/PictureComparer)

# --- Tests -------------------------------------------------------------------
enable_testing()
add_subdirectory(Tests)

# The project that F5 starts in Visual Studio.
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT SmallCaliber)
