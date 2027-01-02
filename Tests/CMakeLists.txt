find_package(directx-headers CONFIG REQUIRED)
find_package(GTest CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

# One executable for all unit tests; the folders mirror SourceCode/.
add_executable(SmallCaliberTests
    Application/FrameMeasurementsTests.cpp
    Application/LaunchOptionsTests.cpp
    Application/MeasuringRunTests.cpp
    Audio/HearingTests.cpp
    Audio/SoundMixTests.cpp
    Audio/SoundSystemTests.cpp
    Core/Files/BinaryFileTests.cpp
    Core/Files/PathTests.cpp
    Core/Files/ProjectDirectoryTests.cpp
    Core/Files/TextFileTests.cpp
    Core/Logging/LogHistoryTests.cpp
    Core/Logging/LogTests.cpp
    Core/Math/AngleTests.cpp
    Core/Time/DurationHistoryTests.cpp
    Core/Time/FixedTimestepTests.cpp
    Core/Time/FrameLimiterTests.cpp
    Core/Time/FrameTimerTests.cpp
    Core/VersionTests.cpp
    Editor/BorderChangesTests.cpp
    Editor/CurveChangesTests.cpp
    Editor/EditorCameraTests.cpp
    Editor/GroundStrokeTests.cpp
    Editor/GroveChangesTests.cpp
    Editor/LevelChangesTests.cpp
    Editor/LevelDocumentTests.cpp
    Editor/LevelFilesTests.cpp
    Editor/LevelHistoryTests.cpp
    Editor/MissionChangesTests.cpp
    Editor/RouteChangesTests.cpp
    Editor/ThingCatalogTests.cpp
    Gameplay/AimAssistTests.cpp
    Gameplay/AimMarksTests.cpp
    Gameplay/BattleSceneTests.cpp
    Gameplay/BestResultsTests.cpp
    Gameplay/BorderTapeTests.cpp
    Gameplay/BreakablesTests.cpp
    Gameplay/CoverTests.cpp
    Gameplay/DrivingMapTests.cpp
    Gameplay/EnemyChaseTests.cpp
    Gameplay/EnemyGunneryTests.cpp
    Gameplay/EnemyOrdersTests.cpp
    Gameplay/EnemyPostTests.cpp
    Gameplay/EnemySensesTests.cpp
    Gameplay/EnemyTests.cpp
    Gameplay/ExhaustSmokeTests.cpp
    Gameplay/FlyingDebrisTests.cpp
    Gameplay/FlyingGlowsTests.cpp
    Gameplay/FlyingShellsTests.cpp
    Gameplay/GameSoundsTests.cpp
    Gameplay/GrovesTests.cpp
    Gameplay/HeavySceneTests.cpp
    Gameplay/HitShockTests.cpp
    Gameplay/HitSignsTests.cpp
    Gameplay/HullSwayTests.cpp
    Gameplay/LevelBuildingTests.cpp
    Gameplay/LevelCatalogTests.cpp
    Gameplay/LevelCheckTests.cpp
    Gameplay/LevelFileTests.cpp
    Gameplay/LevelTextsTests.cpp
    Gameplay/LevelItemsTests.cpp
    Gameplay/LevelResultTests.cpp
    Gameplay/MissionSignsTests.cpp
    Gameplay/MissionsTests.cpp
    Gameplay/MuzzleBlastTests.cpp
    Gameplay/PlantMotionTests.cpp
    Gameplay/PlantsTests.cpp
    Gameplay/PropsTests.cpp
    Gameplay/PlayerTests.cpp
    Gameplay/PuffCloudTests.cpp
    Gameplay/RollingBaleTests.cpp
    Gameplay/RollingBarrelTests.cpp
    Gameplay/ShellImpactTests.cpp
    Gameplay/ShockWavesTests.cpp
    Gameplay/SurfaceMarksTests.cpp
    Gameplay/TankBalanceTests.cpp
    Gameplay/TankDamageTests.cpp
    Gameplay/TankDrivingTests.cpp
    Gameplay/TankGunTests.cpp
    Gameplay/TankRigTests.cpp
    Gameplay/TankStanceTests.cpp
    Gameplay/TankTrafficTests.cpp
    Gameplay/TankTurretTests.cpp
    Gameplay/TargetLockTests.cpp
    Gameplay/TrackEffectsTests.cpp
    Gameplay/TrackPrintsTests.cpp
    Gameplay/TumblingPieceTests.cpp
    Gameplay/WaterEffectsTests.cpp
    Gameplay/WaterMotionTests.cpp
    Gameplay/WayDrivingTests.cpp
    Gameplay/WaySearchTests.cpp
    Input/DeviceSelectorTests.cpp
    Input/GamepadTests.cpp
    Input/KeyboardTests.cpp
    Input/MouseTests.cpp
    Input/PressDetectorTests.cpp
    Input/TankControlsTests.cpp
    Physics/PhysicsWorldTests.cpp
    Platform/DisplayResolutionsTests.cpp
    Platform/ExecutableDirectoryTests.cpp
    Platform/GamepadsTests.cpp
    Platform/InterfaceLookTests.cpp
    Renderer/AntiAliasingTests.cpp
    Renderer/CameraTests.cpp
    Renderer/DeviceFeaturesTests.cpp
    Renderer/DirectXErrorTests.cpp
    Renderer/DrawListTests.cpp
    Renderer/FSRPresetTests.cpp
    Renderer/GrassDataTests.cpp
    Renderer/GroundDataTests.cpp
    Renderer/GroundPiecesTests.cpp
    Renderer/ImageComparisonTests.cpp
    Renderer/ImageDataTests.cpp
    Renderer/JitterTests.cpp
    Renderer/MeshDataTests.cpp
    Renderer/MeshOrderTests.cpp
    Renderer/ModelDataTests.cpp
    Renderer/PostEffectSettingsTests.cpp
    Renderer/SceneLightTests.cpp
    Renderer/ScreenAreaTests.cpp
    Renderer/ShadowTilesTests.cpp
    Renderer/SunViewTests.cpp
    Renderer/TextureDataTests.cpp
    Renderer/TextureTransitionsTests.cpp
    Renderer/VisibilityTests.cpp
    Renderer/WaterDataTests.cpp
    Renderer/WindTests.cpp
    UI/ArmorBarMotionTests.cpp
    UI/ControlSettingsTests.cpp
    UI/DisplaySettingsTests.cpp
    UI/EnemyBarsMotionTests.cpp
    UI/InterfaceSoundsTests.cpp
    UI/LevelReportTests.cpp
    UI/MissionNoteLayoutTests.cpp
    UI/MissionNoteMotionTests.cpp
    UI/SettingsFileTests.cpp
    World/GroundMapTests.cpp
    World/PaintedGroundTests.cpp
    World/LevelCameraTests.cpp
    World/SceneObjectsTests.cpp
)

target_link_libraries(SmallCaliberTests PRIVATE
    SmallCaliberCore
    GTest::gtest
    GTest::gtest_main # main() that runs all tests
    Microsoft::DirectX-Headers
    SDL3::SDL3 # A pretended gamepad
    imgui::imgui
)
# Assets are tested as they are in the repository.
target_compile_definitions(SmallCaliberTests PRIVATE
    ASSETS_DIRECTORY="${PROJECT_SOURCE_DIR}/Assets"
    COMPRESSED_MODELS_DIRECTORY="${CMAKE_BINARY_DIR}/CompressedModels" # What the players receive
    COMPRESSED_TEXTURES_DIRECTORY="${CMAKE_BINARY_DIR}/CompressedTextures"
)
add_dependencies(SmallCaliberTests SmallCaliberAssets)
small_caliber_set_compiler_options(SmallCaliberTests)
small_caliber_precompile_headers(SmallCaliberTests <gtest/gtest.h>)

# Registers every TEST(...) as a test of CTest and of Test Explorer. PRE_TEST lists them when the tests are run and not
# after every build. Listing starts the executable, which can take longer than the default 5 s on a CI machine.
include(GoogleTest)
gtest_discover_tests(SmallCaliberTests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60)
