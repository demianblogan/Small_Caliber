# What a player receives. After the build of Release, one command makes the archive in Build/Package/:
#
#   cpack --preset release
#
# Inside is one folder:
#
#   SmallCaliber.exe
#   Assets/, Shaders/, D3D12/, FSR/, DLSS/
#                               The same files that the build puts next to the game
#   *.dll                       The C++ runtime of Microsoft, so the player does not have to install it
#   LICENSE.md                  The license of the game
#   Licenses/                   The licenses of the libraries inside the game
#
# Included from SourceCode/CMakeLists.txt, because the target of the Agility SDK is known only there.

# --- Game --------------------------------------------------------------------
install(TARGETS SmallCaliber RUNTIME DESTINATION .)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE.md DESTINATION .)
install(FILES $<TARGET_FILE:Microsoft::DirectX12-Core> DESTINATION D3D12)
install(FILES ${FSR_LIBRARIES} DESTINATION FSR)
install(FILES ${DLSS_LIBRARIES} DESTINATION DLSS)

# The slash at the end copies what is in the folder and not the folder itself.
install(DIRECTORY ${PROJECT_SOURCE_DIR}/Assets/ DESTINATION Assets PATTERN Models EXCLUDE PATTERN Textures EXCLUDE)
install(FILES ${COMPRESSED_MODELS} DESTINATION Assets/Models)
install(FILES ${COMPRESSED_TEXTURES} DESTINATION Assets/Textures)

# Taken from the list and not from the output folder, where files of deleted shaders may lie.
get_target_property(SHADER_FILES SmallCaliberShaders COMPILED_FILES)
install(FILES ${SHADER_FILES} DESTINATION Shaders)

# --- C++ runtime of Microsoft ------------------------------------------------
# The rule of the module itself would also run in Debug, whose runtime may not be given to others.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION . CONFIGURATIONS Release)

# --- Licenses of the libraries -----------------------------------------------
# The same list with more details is in Documentation/THIRD_PARTY.md. The licenses of the fonts are in Assets/Fonts/.
foreach(PORT IN ITEMS
    box2d
    cgltf
    d3d12-memory-allocator
    directx-headers
    directx12-agility
    entt
    fmt
    glm
    imgui
    miniaudio
    nlohmann-json
    sdl3
    spdlog
    stb
)
    install(FILES ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${PORT}/copyright
        DESTINATION Licenses
        RENAME ${PORT}.txt
    )
endforeach()

# Not from vcpkg, see FSR.cmake and DLSS.cmake.
install(FILES ${FSR_LICENSE} DESTINATION Licenses RENAME fsr.txt)
install(FILES ${DLSS_LICENSE} DESTINATION Licenses RENAME dlss.txt)
# The library of NVIDIA contains software of others, whose licenses are only in its manual.
install(FILES ${PROJECT_SOURCE_DIR}/Documentation/Licenses/DLSSComponents.txt
    DESTINATION Licenses
    RENAME dlss-components.txt
)

# --- Archive -----------------------------------------------------------------
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_DIRECTORY ${PROJECT_SOURCE_DIR}/Build/Package)
# The release workflow compares this name with the tag, so a forgotten "-dev" or an old version stops the release.
set(CPACK_PACKAGE_FILE_NAME SmallCaliber-${PROJECT_VERSION}${SMALL_CALIBER_VERSION_SUFFIX}-Windows-x64)
include(CPack)
