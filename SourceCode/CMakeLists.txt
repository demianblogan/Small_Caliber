# --- Dependencies ------------------------------------------------------------
find_package(box2d CONFIG REQUIRED)
find_package(directx-headers CONFIG REQUIRED)
# The package looks for the library d3d12 of the Windows SDK, which CMake cannot find by itself for Visual Studio. The
# linker of Visual Studio knows where it is, so the name is enough.
set(D3D12_LIB d3d12.lib)
find_package(directx-dxc CONFIG REQUIRED) # Sets DIRECTX_DXC_TOOL, the shader compiler
find_package(directx12-agility CONFIG REQUIRED)
find_package(D3D12MemoryAllocator CONFIG REQUIRED)
find_package(EnTT CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED) # After SDL3, which it uses
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(Stb REQUIRED)
# Headers without a package of CMake
find_path(CGLTF_INCLUDE_DIR cgltf.h REQUIRED)
find_path(MINIAUDIO_INCLUDE_DIR miniaudio.h REQUIRED)

# --- Generated sources -------------------------------------------------------
# The version lives only in project(... VERSION ...) of the root CMakeLists.txt. It is written into a .cpp and not
# into a header, so changing it recompiles one file.
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/Generated)
configure_file(Core/Version.cpp.in ${GENERATED_DIR}/Core/Version.cpp @ONLY)

# --- Library: all code of the game except the entry point --------------------
add_library(SmallCaliberCore STATIC
    Application/Application.cpp
    Application/Application.h
    Application/FrameMeasurements.cpp
    Application/FrameMeasurements.h
    Application/LaunchOptions.cpp
    Application/LaunchOptions.h
    Application/MeasurementReport.cpp
    Application/MeasurementReport.h
    Application/MeasuringRun.cpp
    Application/MeasuringRun.h

    Audio/Hearing.cpp
    Audio/Hearing.h
    Audio/Miniaudio.cpp
    Audio/Sound.h
    Audio/SoundMix.cpp
    Audio/SoundMix.h
    Audio/SoundSystem.cpp
    Audio/SoundSystem.h

    Core/BuildConfiguration.h
    Core/Files/BinaryFile.cpp
    Core/Files/BinaryFile.h
    Core/Files/Path.cpp
    Core/Files/Path.h
    Core/Files/ProjectDirectory.cpp
    Core/Files/ProjectDirectory.h
    Core/Files/TextFile.cpp
    Core/Files/TextFile.h
    Core/Logging/Log.cpp
    Core/Logging/Log.h
    Core/Logging/LogHistory.cpp
    Core/Logging/LogHistory.h
    Core/Math/Angle.cpp
    Core/Math/Angle.h
    Core/Math/RandomGenerator.h
    Core/Profiling/Profiler.h
    Core/Profiling/VideoCardTimeline.cpp
    Core/Profiling/VideoCardTimeline.h
    Core/Time/Clock.h
    Core/Time/DurationHistory.cpp
    Core/Time/DurationHistory.h
    Core/Time/FixedTimestep.cpp
    Core/Time/FixedTimestep.h
    Core/Time/FrameLimiter.cpp
    Core/Time/FrameLimiter.h
    Core/Time/FrameTimer.cpp
    Core/Time/FrameTimer.h
    Core/Version.h
    ${GENERATED_DIR}/Core/Version.cpp

    Editor/BorderChanges.cpp
    Editor/BorderChanges.h
    Editor/CatalogPictures.cpp
    Editor/CatalogPictures.h
    Editor/CurveChanges.cpp
    Editor/CurveChanges.h
    Editor/CurveTool.cpp
    Editor/CurveTool.h
    Editor/DrivingView.cpp
    Editor/DrivingView.h
    Editor/EditorCamera.cpp
    Editor/EditorCamera.h
    Editor/FileTool.cpp
    Editor/FileTool.h
    Editor/GroundPictures.cpp
    Editor/GroundPictures.h
    Editor/GroundStroke.cpp
    Editor/GroundStroke.h
    Editor/GroundTool.cpp
    Editor/GroundTool.h
    Editor/GroveBrush.cpp
    Editor/GroveBrush.h
    Editor/GroveChanges.cpp
    Editor/GroveChanges.h
    Editor/Inspector.cpp
    Editor/Inspector.h
    Editor/LevelChanges.cpp
    Editor/LevelChanges.h
    Editor/LevelDocument.cpp
    Editor/LevelDocument.h
    Editor/LevelEditor.cpp
    Editor/LevelEditor.h
    Editor/LevelFiles.cpp
    Editor/LevelFiles.h
    Editor/LevelHistory.cpp
    Editor/LevelHistory.h
    Editor/LevelPainter.cpp
    Editor/LevelPainter.h
    Editor/LevelTool.cpp
    Editor/LevelTool.h
    Editor/LevelsWindow.cpp
    Editor/LevelsWindow.h
    Editor/MissionChanges.cpp
    Editor/MissionChanges.h
    Editor/MissionSection.cpp
    Editor/MissionSection.h
    Editor/PanelEdge.cpp
    Editor/PanelEdge.h
    Editor/PlaceTool.cpp
    Editor/PlaceTool.h
    Editor/RangeView.cpp
    Editor/RangeView.h
    Editor/RouteChanges.cpp
    Editor/RouteChanges.h
    Editor/RouteTool.cpp
    Editor/RouteTool.h
    Editor/SelectTool.cpp
    Editor/SelectTool.h
    Editor/ThingCatalog.cpp
    Editor/ThingCatalog.h
    Editor/Tiles.cpp
    Editor/Tiles.h

    Gameplay/AimAssist.cpp
    Gameplay/AimAssist.h
    Gameplay/AimMarks.cpp
    Gameplay/AimMarks.h
    Gameplay/BattleScene.cpp
    Gameplay/BattleScene.h
    Gameplay/BestResults.cpp
    Gameplay/BestResults.h
    Gameplay/BorderTape.cpp
    Gameplay/BorderTape.h
    Gameplay/Breakables.cpp
    Gameplay/Breakables.h
    Gameplay/Cover.cpp
    Gameplay/DrivingMap.cpp
    Gameplay/DrivingMap.h
    Gameplay/DrivingObstacle.cpp
    Gameplay/DrivingObstacle.h
    Gameplay/Emitter.h
    Gameplay/Enemy.cpp
    Gameplay/Enemy.h
    Gameplay/EnemyChase.cpp
    Gameplay/EnemyChase.h
    Gameplay/EnemyGunnery.cpp
    Gameplay/EnemyGunnery.h
    Gameplay/EnemyOrders.cpp
    Gameplay/EnemyOrders.h
    Gameplay/EnemyPost.cpp
    Gameplay/EnemyPost.h
    Gameplay/EnemyRanges.cpp
    Gameplay/EnemyRanges.h
    Gameplay/EnemySenses.cpp
    Gameplay/EnemySenses.h
    Gameplay/ExhaustSmoke.cpp
    Gameplay/ExhaustSmoke.h
    Gameplay/Fires.cpp
    Gameplay/Fires.h
    Gameplay/FlyingDebris.cpp
    Gameplay/FlyingDebris.h
    Gameplay/FlyingGlows.cpp
    Gameplay/FlyingGlows.h
    Gameplay/FlyingShells.cpp
    Gameplay/FlyingShells.h
    Gameplay/GameSession.cpp
    Gameplay/GameSession.h
    Gameplay/GameSounds.cpp
    Gameplay/GameSounds.h
    Gameplay/GroundShapes.cpp
    Gameplay/GroundShapes.h
    Gameplay/Groves.cpp
    Gameplay/Groves.h
    Gameplay/HeavyScene.cpp
    Gameplay/HeavyScene.h
    Gameplay/HitShock.cpp
    Gameplay/HitShock.h
    Gameplay/HitSigns.cpp
    Gameplay/HitSigns.h
    Gameplay/HullSway.cpp
    Gameplay/HullSway.h
    Gameplay/Level.h
    Gameplay/LevelBorder.cpp
    Gameplay/LevelBorder.h
    Gameplay/LevelBuilding.cpp
    Gameplay/LevelBuilding.h
    Gameplay/LevelCatalog.cpp
    Gameplay/LevelCatalog.h
    Gameplay/LevelCheck.cpp
    Gameplay/LevelCheck.h
    Gameplay/LevelFile.cpp
    Gameplay/LevelFile.h
    Gameplay/LevelTexts.cpp
    Gameplay/LevelTexts.h
    Gameplay/LevelItems.cpp
    Gameplay/LevelItems.h
    Gameplay/LevelResult.cpp
    Gameplay/LevelResult.h
    Gameplay/LooseParts.cpp
    Gameplay/LooseParts.h
    Gameplay/MissionSigns.cpp
    Gameplay/MissionSigns.h
    Gameplay/Missions.cpp
    Gameplay/Missions.h
    Gameplay/ModelLoading.cpp
    Gameplay/ModelLoading.h
    Gameplay/MuzzleBlast.cpp
    Gameplay/MuzzleBlast.h
    Gameplay/NumberProperty.h
    Gameplay/PlantMotion.cpp
    Gameplay/PlantMotion.h
    Gameplay/Plants.cpp
    Gameplay/Plants.h
    Gameplay/Player.cpp
    Gameplay/Player.h
    Gameplay/Props.cpp
    Gameplay/Props.h
    Gameplay/PuffCloud.cpp
    Gameplay/PuffCloud.h
    Gameplay/RollingBale.cpp
    Gameplay/RollingBale.h
    Gameplay/RollingBarrel.cpp
    Gameplay/RollingBarrel.h
    Gameplay/ShellImpact.cpp
    Gameplay/ShellImpact.h
    Gameplay/ShockWaves.cpp
    Gameplay/ShockWaves.h
    Gameplay/Solid.cpp
    Gameplay/Solid.h
    Gameplay/StartPlace.h
    Gameplay/SurfaceMarks.cpp
    Gameplay/SurfaceMarks.h
    Gameplay/TankBalance.cpp
    Gameplay/TankBalance.h
    Gameplay/TankDamage.cpp
    Gameplay/TankDamage.h
    Gameplay/TankDriving.cpp
    Gameplay/TankDriving.h
    Gameplay/TankGun.cpp
    Gameplay/TankGun.h
    Gameplay/TankHulls.cpp
    Gameplay/TankHulls.h
    Gameplay/TankRig.cpp
    Gameplay/TankRig.h
    Gameplay/TankShape.cpp
    Gameplay/TankShape.h
    Gameplay/TankStance.cpp
    Gameplay/TankStance.h
    Gameplay/TankTraffic.cpp
    Gameplay/TankTraffic.h
    Gameplay/TankTurret.cpp
    Gameplay/TankTurret.h
    Gameplay/TankWreck.cpp
    Gameplay/TankWreck.h
    Gameplay/TargetLock.cpp
    Gameplay/TargetLock.h
    Gameplay/TrackEffects.cpp
    Gameplay/TrackEffects.h
    Gameplay/TrackPrints.cpp
    Gameplay/TrackPrints.h
    Gameplay/TumblingPiece.cpp
    Gameplay/TumblingPiece.h
    Gameplay/WaterEffects.cpp
    Gameplay/WaterEffects.h
    Gameplay/WaterMotion.cpp
    Gameplay/WaterMotion.h
    Gameplay/WayDriving.cpp
    Gameplay/WayDriving.h
    Gameplay/WaySearch.cpp
    Gameplay/WaySearch.h

    Input/Binding.h
    Input/DeviceSelector.cpp
    Input/DeviceSelector.h
    Input/Gamepad.cpp
    Input/Gamepad.h
    Input/InputDevices.cpp
    Input/InputDevices.h
    Input/Key.h
    Input/Keyboard.cpp
    Input/Keyboard.h
    Input/Mouse.cpp
    Input/Mouse.h
    Input/PressDetector.cpp
    Input/PressDetector.h
    Input/TankControls.cpp
    Input/TankControls.h

    Physics/PhysicsWorld.cpp
    Physics/PhysicsWorld.h

    Platform/DebugInterface.cpp
    Platform/DebugInterface.h
    Platform/DisplayResolutions.cpp
    Platform/DisplayResolutions.h
    Platform/ErrorDialog.cpp
    Platform/ErrorDialog.h
    Platform/ExecutableDirectory.cpp
    Platform/ExecutableDirectory.h
    Platform/Gamepads.cpp
    Platform/Gamepads.h
    Platform/InterfaceLook.cpp
    Platform/InterfaceLook.h
    Platform/ProcessorName.cpp
    Platform/ProcessorName.h
    Platform/RecycleBin.cpp
    Platform/RecycleBin.h
    Platform/SDLLibrary.cpp
    Platform/SDLLibrary.h
    Platform/ScreenMode.h
    Platform/Sleep.cpp
    Platform/Sleep.h
    Platform/UserDirectory.cpp
    Platform/UserDirectory.h
    Platform/Window.cpp
    Platform/Window.h

    Renderer/AntiAliasing.h
    Renderer/Camera.cpp
    Renderer/Camera.h
    Renderer/CommandQueue.cpp
    Renderer/CommandQueue.h
    Renderer/CompiledShader.cpp
    Renderer/CompiledShader.h
    Renderer/DLSSPreset.h
    Renderer/DLSSUpscaler.cpp
    Renderer/DLSSUpscaler.h
    Renderer/DebrisPiece.h
    Renderer/DebugInterfaceRenderer.cpp
    Renderer/DebugInterfaceRenderer.h
    Renderer/DescriptorHeap.cpp
    Renderer/DescriptorHeap.h
    Renderer/Device.cpp
    Renderer/Device.h
    Renderer/DeviceFeatures.cpp
    Renderer/DeviceFeatures.h
    Renderer/DirectXError.cpp
    Renderer/DirectXError.h
    Renderer/DrawList.cpp
    Renderer/DrawList.h
    Renderer/Beacon.h
    Renderer/Flame.h
    Renderer/FlameNoise.cpp
    Renderer/FlameNoise.h
    Renderer/FSRPreset.cpp
    Renderer/FSRPreset.h
    Renderer/FSRUpscaler.cpp
    Renderer/FSRUpscaler.h
    Renderer/GPUTimer.cpp
    Renderer/GPUTimer.h
    Renderer/GraphicsPipeline.cpp
    Renderer/GraphicsPipeline.h
    Renderer/Glow.h
    Renderer/Grass.cpp
    Renderer/Grass.h
    Renderer/GrassData.cpp
    Renderer/GrassData.h
    Renderer/GrassPlants.cpp
    Renderer/GrassPlants.h
    Renderer/Ground.cpp
    Renderer/Ground.h
    Renderer/GroundData.cpp
    Renderer/GroundData.h
    Renderer/GroundPieces.cpp
    Renderer/GroundPieces.h
    Renderer/HitMark.h
    Renderer/ImageComparison.cpp
    Renderer/ImageComparison.h
    Renderer/ImageData.cpp
    Renderer/ImageData.h
    Renderer/Jitter.cpp
    Renderer/Jitter.h
    Renderer/Lamp.h
    Renderer/LightingSettings.h
    Renderer/Mark.h
    Renderer/Mesh.cpp
    Renderer/Mesh.h
    Renderer/MeshData.cpp
    Renderer/MeshData.h
    Renderer/MeshOrder.cpp
    Renderer/MeshOrder.h
    Renderer/Model.cpp
    Renderer/Model.h
    Renderer/ModelData.cpp
    Renderer/ModelData.h
    Renderer/PassTime.cpp
    Renderer/PassTime.h
    Renderer/PictureCapture.cpp
    Renderer/PictureCapture.h
    Renderer/PostEffectSettings.h
    Renderer/Puff.h
    Renderer/RenderGraph.cpp
    Renderer/RenderGraph.h
    Renderer/RenderSystem.cpp
    Renderer/RenderSystem.h
    Renderer/RenderTexture.cpp
    Renderer/RenderTexture.h
    Renderer/ResourceUploader.cpp
    Renderer/ResourceUploader.h
    Renderer/Scene.h
    Renderer/SceneLight.cpp
    Renderer/SceneLight.h
    Renderer/ScreenArea.cpp
    Renderer/ScreenArea.h
    Renderer/ShaderConstants.h
    Renderer/ShadowTiles.cpp
    Renderer/ShadowTiles.h
    Renderer/SunView.cpp
    Renderer/SunView.h
    Renderer/SurfaceMark.h
    Renderer/SwapChain.cpp
    Renderer/SwapChain.h
    Renderer/Tape.h
    Renderer/Texture.cpp
    Renderer/Texture.h
    Renderer/TextureData.cpp
    Renderer/TextureData.h
    Renderer/TextureTransitions.cpp
    Renderer/TextureTransitions.h
    Renderer/TrackMap.cpp
    Renderer/TrackMap.h
    Renderer/TrackPrint.h
    Renderer/UploadBuffer.cpp
    Renderer/UploadBuffer.h
    Renderer/UpscalerFrame.h
    Renderer/Visibility.cpp
    Renderer/Visibility.h
    Renderer/Water.cpp
    Renderer/Water.h
    Renderer/WaterData.cpp
    Renderer/WaterData.h
    Renderer/WaterPush.h
    Renderer/WaterSurface.cpp
    Renderer/WaterSurface.h
    Renderer/Wind.cpp
    Renderer/Wind.h

    UI/ArmorBar.cpp
    UI/ArmorBar.h
    UI/ArmorBarMotion.cpp
    UI/ArmorBarMotion.h
    UI/AudioSettings.h
    UI/AudioWindow.cpp
    UI/AudioWindow.h
    UI/ControlSettings.cpp
    UI/ControlSettings.h
    UI/ControlsWindow.cpp
    UI/ControlsWindow.h
    UI/DamageNumbers.cpp
    UI/DamageNumbers.h
    UI/DeveloperConsole.cpp
    UI/DeveloperConsole.h
    UI/DisplaySettings.cpp
    UI/DisplaySettings.h
    UI/DrivingViewSettings.h
    UI/EnemyBars.cpp
    UI/EnemyBars.h
    UI/EnemyBarsMotion.cpp
    UI/EnemyBarsMotion.h
    UI/EditorSettings.h
    UI/GameplaySettings.h
    UI/GameplayWindow.cpp
    UI/GameplayWindow.h
    UI/GraphicsSettings.h
    UI/InterfaceSounds.cpp
    UI/InterfaceSounds.h
    UI/LevelReport.cpp
    UI/LevelReport.h
    UI/LevelReportLayout.cpp
    UI/LevelReportLayout.h
    UI/LevelsMenu.cpp
    UI/LevelsMenu.h
    UI/LightControls.cpp
    UI/LightControls.h
    UI/LightingWindow.cpp
    UI/LightingWindow.h
    UI/LogWindow.cpp
    UI/LogWindow.h
    UI/MissionNote.cpp
    UI/MissionNote.h
    UI/MissionNoteLayout.cpp
    UI/MissionNoteLayout.h
    UI/MissionNoteMotion.cpp
    UI/MissionNoteMotion.h
    UI/PaperShapes.cpp
    UI/PaperShapes.h
    UI/PerformanceView.cpp
    UI/PerformanceView.h
    UI/PropertyRows.cpp
    UI/PropertyRows.h
    UI/ScreenShapes.cpp
    UI/ScreenShapes.h
    UI/Settings.h
    UI/SettingsFile.cpp
    UI/SettingsFile.h
    UI/UnitsWindow.cpp
    UI/UnitsWindow.h
    UI/Windows.cpp
    UI/Windows.h

    World/Components.h
    World/GroundMap.cpp
    World/GroundMap.h
    World/LevelCamera.cpp
    World/LevelCamera.h
    World/PaintedGround.cpp
    World/PaintedGround.h
    World/SceneObjects.cpp
    World/SceneObjects.h
)

target_include_directories(SmallCaliberCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(SmallCaliberCore SYSTEM PRIVATE 
    ${CGLTF_INCLUDE_DIR}
    ${DLSS_INCLUDE_DIR}
    ${FSR_INCLUDE_DIR}
    ${MINIAUDIO_INCLUDE_DIR}
    ${Stb_INCLUDE_DIR}
)
# glm calculates depth from 0 to 1, as Direct3D expects, and not from -1 to 1, as OpenGL does.
target_compile_definitions(SmallCaliberCore PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE)
target_link_libraries(SmallCaliberCore
    PUBLIC
        EnTT::EnTT
        glm::glm
    PRIVATE
        GPUOpen::D3D12MemoryAllocator
        Microsoft::DirectX-Headers # Found before the older d3d12.h of the Windows SDK
        SDL3::SDL3
        box2d::box2d
        d3d12
        dxgi
        imgui::imgui
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        ${DLSS_LINK_LIBRARY}
)
small_caliber_set_compiler_options(SmallCaliberCore)
small_caliber_precompile_headers(SmallCaliberCore)

if(SMALL_CALIBER_PROFILER)
    find_package(Tracy CONFIG REQUIRED)
    target_compile_definitions(SmallCaliberCore PUBLIC SMALL_CALIBER_PROFILER)
    target_link_libraries(SmallCaliberCore PRIVATE Tracy::TracyClient)
endif()

# --- Shaders -----------------------------------------------------------------
small_caliber_add_shaders(SmallCaliberShaders ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/Shaders
    Renderer/Shaders/AmbientOcclusion.hlsl
    Renderer/Shaders/AmbientOcclusionBlur.hlsl
    Renderer/Shaders/BloomBlur.hlsl
    Renderer/Shaders/CloudMap.hlsl
    Renderer/Shaders/Debris.hlsl
    Renderer/Shaders/Beacon.hlsl
    Renderer/Shaders/Flame.hlsl
    Renderer/Shaders/FlameBloom.hlsl
    Renderer/Shaders/Glow.hlsl
    Renderer/Shaders/Grass.hlsl
    Renderer/Shaders/GrassMotion.hlsl
    Renderer/Shaders/Ground.hlsl
    Renderer/Shaders/GroundMotion.hlsl
    Renderer/Shaders/Mark.hlsl
    Renderer/Shaders/Mesh.hlsl
    Renderer/Shaders/Motion.hlsl
    Renderer/Shaders/Puff.hlsl
    Renderer/Shaders/ShadowTiles.hlsl
    Renderer/Shaders/SoftEffects.hlsl
    Renderer/Shaders/SurfaceMark.hlsl
    Renderer/Shaders/Tape.hlsl
    Renderer/Shaders/TapeMotion.hlsl
    Renderer/Shaders/TemporalAntiAliasing.hlsl
    Renderer/Shaders/ToneMapping.hlsl
    Renderer/Shaders/TrackPrint.hlsl
    Renderer/Shaders/Water.hlsl
    VERTEX_ONLY
        Renderer/Shaders/GrassDepth.hlsl
        Renderer/Shaders/GroundDepth.hlsl
        Renderer/Shaders/Shadow.hlsl
    COMPUTE
        Renderer/Shaders/GrassPlants.hlsl
        Renderer/Shaders/WaterSurface.hlsl
    SHARED
        Renderer/Shaders/Damage.hlsli
        Renderer/Shaders/EffectDepth.hlsli
        Renderer/Shaders/Flame.hlsli
        Renderer/Shaders/GrassPlant.hlsli
        Renderer/Shaders/GrassShape.hlsli
        Renderer/Shaders/GroundShape.hlsli
        Renderer/Shaders/GroundSurface.hlsli
        Renderer/Shaders/Lighting.hlsli
        Renderer/Shaders/MeshShape.hlsli
        Renderer/Shaders/Noise.hlsli
        Renderer/Shaders/Particle.hlsli
        Renderer/Shaders/ShockWave.hlsli
        Renderer/Shaders/WaterNet.hlsli
        Renderer/Shaders/Wind.hlsli
)

# --- Assets ------------------------------------------------------------------
# Models and textures are compressed, see Tools/AssetCompressor. Both configurations share the result, and it is made again only
# when the file or the program has changed.
set(COMPRESSED_MODELS_DIR ${CMAKE_BINARY_DIR}/CompressedModels)
file(GLOB MODELS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/Assets/Models/*.glb)
set(COMPRESSED_MODELS)
foreach(MODEL IN LISTS MODELS)
    cmake_path(GET MODEL FILENAME NAME)
    add_custom_command(
        OUTPUT ${COMPRESSED_MODELS_DIR}/${NAME}
        COMMAND AssetCompressor ${MODEL} ${COMPRESSED_MODELS_DIR}/${NAME}
        DEPENDS AssetCompressor ${MODEL}
        COMMENT "Compressing the textures of ${NAME}"
        VERBATIM
    )
    list(APPEND COMPRESSED_MODELS ${COMPRESSED_MODELS_DIR}/${NAME})
endforeach()

set(COMPRESSED_TEXTURES_DIR ${CMAKE_BINARY_DIR}/CompressedTextures)
file(GLOB TEXTURES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/Assets/Textures/*.png)
set(COMPRESSED_TEXTURES)
foreach(TEXTURE IN LISTS TEXTURES)
    cmake_path(GET TEXTURE STEM NAME)
    add_custom_command(
        OUTPUT ${COMPRESSED_TEXTURES_DIR}/${NAME}.dds
        COMMAND AssetCompressor ${TEXTURE} ${COMPRESSED_TEXTURES_DIR}/${NAME}.dds
        DEPENDS AssetCompressor ${TEXTURE}
        COMMENT "Compressing the texture ${NAME}"
        VERBATIM
    )
    list(APPEND COMPRESSED_TEXTURES ${COMPRESSED_TEXTURES_DIR}/${NAME}.dds)
endforeach()

# Everything else is copied as it is.
file(GLOB ASSET_DIRS LIST_DIRECTORIES TRUE CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/Assets/*)
list(REMOVE_ITEM ASSET_DIRS ${PROJECT_SOURCE_DIR}/Assets/Models ${PROJECT_SOURCE_DIR}/Assets/Textures)
set(OUTPUT_ASSETS_DIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/Assets)
set(COPY_COMMANDS)
foreach(ASSET_DIR IN LISTS ASSET_DIRS)
    cmake_path(GET ASSET_DIR FILENAME NAME)
    list(APPEND COPY_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${ASSET_DIR} ${OUTPUT_ASSETS_DIR}/${NAME}
    )
endforeach()

# Runs in every build, but copies only what has changed.
add_custom_target(SmallCaliberAssets
    ${COPY_COMMANDS}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${OUTPUT_ASSETS_DIR}/Models ${OUTPUT_ASSETS_DIR}/Textures
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${COMPRESSED_MODELS} ${OUTPUT_ASSETS_DIR}/Models
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${COMPRESSED_TEXTURES} ${OUTPUT_ASSETS_DIR}/Textures
    DEPENDS ${COMPRESSED_MODELS} ${COMPRESSED_TEXTURES}
    VERBATIM
)

# --- Executable --------------------------------------------------------------
add_executable(SmallCaliber
    AgilitySDK.cpp
    Main.cpp
)

target_link_libraries(SmallCaliber PRIVATE
    SmallCaliberCore
    Microsoft::DirectX-Headers # AgilitySDK.cpp
)
small_caliber_set_compiler_options(SmallCaliber)
# Building the game also compiles the shaders and copies the assets.
add_dependencies(SmallCaliber SmallCaliberShaders SmallCaliberAssets)

# Windows opens no console beside the game: the game shows its log itself. Such a program would start in WinMain() instead of wmain(), which the linker
# option changes back.
set_target_properties(SmallCaliber PROPERTIES WIN32_EXECUTABLE TRUE)
target_link_options(SmallCaliber PRIVATE /ENTRY:wmainCRTStartup)

# Direct3D 12 of the Agility SDK goes next to the game, see AgilitySDK.cpp. The debug layer is needed only in Debug.
add_custom_command(TARGET SmallCaliber POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:SmallCaliber>/D3D12
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:Microsoft::DirectX12-Core>
        $<$<CONFIG:Debug>:$<TARGET_FILE:Microsoft::DirectX12-Layers>>
        $<TARGET_FILE_DIR:SmallCaliber>/D3D12
    COMMAND_EXPAND_LISTS
    VERBATIM
)

# FSR and DLSS have folders of their own too, see FSRUpscaler.cpp and DLSSUpscaler.cpp.
add_custom_command(TARGET SmallCaliber POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:SmallCaliber>/FSR
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FSR_LIBRARIES} $<TARGET_FILE_DIR:SmallCaliber>/FSR
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:SmallCaliber>/DLSS
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DLSS_LIBRARIES} $<TARGET_FILE_DIR:SmallCaliber>/DLSS
    VERBATIM
)

# --- Archive for players -----------------------------------------------------
include(${PROJECT_SOURCE_DIR}/CMake/Packaging.cmake)
