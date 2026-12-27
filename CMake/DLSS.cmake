# DLSS of NVIDIA smooths the picture and stretches a smaller one on GeForce RTX cards. Its license allows giving the files to
# others only as a part of the game, so they are not in the repository, and vcpkg does not have them. The files of one version
# are downloaded into the build folder. The hash makes sure that they are exactly the files the game was tested with. What is
# there already is not downloaded again.
#
# Sets:
#   DLSS_INCLUDE_DIR   The folder with the headers
#   DLSS_LINK_LIBRARY  Finds the driver and loads the library below; there is another one for Debug
#   DLSS_LIBRARIES     What lies in the folder DLSS/ next to the game
#   DLSS_LICENSE       The license, which has to be given to the players too

include(${CMAKE_CURRENT_LIST_DIR}/DownloadFile.cmake)

set(DLSS_VERSION 310.9.16)
set(DLSS_DIR ${CMAKE_BINARY_DIR}/ThirdParty/DLSS-${DLSS_VERSION})

function(small_caliber_download_dlss_file PATH HASH)
    set(URL https://raw.githubusercontent.com/NVIDIA/DLSS/v${DLSS_VERSION}/${PATH})
    small_caliber_download_file(${URL} ${DLSS_DIR}/${PATH} ${HASH})
endfunction()

small_caliber_download_dlss_file(include/nvsdk_ngx.h
    dc38e7467cf415379c9d12ae1b6e4a494c453ed92720fb53e92aecb523e7b848)
small_caliber_download_dlss_file(include/nvsdk_ngx_defs.h
    ea23f33497cd274860d1c25a97644fce807dcb0037c594547203343103fad03e)
small_caliber_download_dlss_file(include/nvsdk_ngx_helpers.h
    5bcbadfe7478b802cf6d3aca4dc5ddd7d0889b99726e69c63f9e9bd555f44471)
small_caliber_download_dlss_file(include/nvsdk_ngx_helpers_cuda.h
    f2851a76107bdf4fbcb7b261f3c35573c312d8ecb4bc18fb02d9e2cec7705042)
small_caliber_download_dlss_file(include/nvsdk_ngx_helpers_d3d.h
    ec75224f36ed6580baaf250fa83620405ad81a1d98c2c436654a0c9cf6a6b8ba)
small_caliber_download_dlss_file(include/nvsdk_ngx_params.h
    943bc8cc5cdae03b6303016fbad3183636f2335ae27a2d18776798c3b4efabbc)
small_caliber_download_dlss_file(lib/Windows_x86_64/x64/nvsdk_ngx_d.lib
    bc43df9ec032004fde681d3e3afd01cde239e03a0125b822e88674c84287f99c)
small_caliber_download_dlss_file(lib/Windows_x86_64/x64/nvsdk_ngx_d_dbg.lib
    3f804d50b0323baa2c4976c4c94e2454c4a3f9c6c04e7d1f2302392d5add0009)
small_caliber_download_dlss_file(lib/Windows_x86_64/rel/nvngx_dlss.dll
    d00b5b0ab29c3ca101b70c3a5ecb3a01b7ef33766a3383a28a18623083e6123e)
small_caliber_download_dlss_file(LICENSE.txt
    d4216e39ebef5f9b50a6712ebb37beeb5379862a67733a9999c651f21592aaf0)

set(DLSS_INCLUDE_DIR ${DLSS_DIR}/include)
# The "d" stands for the C++ runtime as a DLL, which the whole game uses.
set(DLSS_LINK_LIBRARY ${DLSS_DIR}/lib/Windows_x86_64/x64/$<IF:$<CONFIG:Debug>,nvsdk_ngx_d_dbg.lib,nvsdk_ngx_d.lib>)
set(DLSS_LIBRARIES ${DLSS_DIR}/lib/Windows_x86_64/rel/nvngx_dlss.dll)
set(DLSS_LICENSE ${DLSS_DIR}/LICENSE.txt)
