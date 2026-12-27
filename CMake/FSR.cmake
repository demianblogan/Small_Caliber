# FSR of AMD smooths the picture and stretches a smaller one. AMD gives it out only as finished, signed libraries, and vcpkg
# does not have them. So the files of one version are downloaded into the build folder. The hash makes sure that they are
# exactly the files the game was tested with. What is there already is not downloaded again.
#
# Sets:
#   FSR_INCLUDE_DIR   The folder with the headers
#   FSR_LIBRARIES     What lies in the folder FSR/ next to the game
#   FSR_LICENSE       The license, which has to be given to the players too

set(FSR_VERSION 2.4.0)
set(FSR_DIR ${CMAKE_BINARY_DIR}/ThirdParty/FSR-${FSR_VERSION})

function(small_caliber_download_fsr_file PATH HASH)
    set(URL https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v${FSR_VERSION}/Kits/FidelityFX/${PATH})
    file(DOWNLOAD ${URL} ${FSR_DIR}/${PATH}
        EXPECTED_HASH SHA256=${HASH}
        TLS_VERIFY ON
        INACTIVITY_TIMEOUT 60
    )
endfunction()

small_caliber_download_fsr_file(api/include/ffx_api.h
    4d9dcf243ef5efbf03340a02f16b51a22053243a22e8a9a0b3ce91c26982b4bf)
small_caliber_download_fsr_file(api/include/ffx_api_types.h
    53f07c113a9ba493f297656e4481b6539aed0afc9f3cc8da682aa477d270c46c)
small_caliber_download_fsr_file(api/include/dx12/ffx_api_dx12.h
    c9afbc3c4c673723e9e5369a666f0ff54560543b5a93537f8ff453bf1c3bf530)
small_caliber_download_fsr_file(upscalers/include/ffx_upscale.h
    13091e7fe5fd9c82b1fb7c044b9f08f664d9653f599d2ea500738709236fca4d)
small_caliber_download_fsr_file(signedbin/amd_fidelityfx_loader_dx12.dll
    e2191d3c0828be45eb8affd4e3ec0378f2293adc345b772a7170edcf3b021ecb)
small_caliber_download_fsr_file(signedbin/amd_fidelityfx_upscaler_dx12.dll
    aad4fccccb29084a655f9a4f9f613bd22c8c03fb4a0f8840148cc6543b4ccace)
small_caliber_download_fsr_file(docs/license.md
    32357259b965d6a8001e9e508ba60eda6034027c5923a7d226ffbaff813c2bfb)

set(FSR_INCLUDE_DIR ${FSR_DIR})
set(FSR_LIBRARIES
    ${FSR_DIR}/signedbin/amd_fidelityfx_loader_dx12.dll
    ${FSR_DIR}/signedbin/amd_fidelityfx_upscaler_dx12.dll
)
set(FSR_LICENSE ${FSR_DIR}/docs/license.md)
