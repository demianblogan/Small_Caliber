// Tells Windows to run the game with the Direct3D 12 that lies next to it in the folder D3D12/ (the Agility SDK) and not
// with the older one that is a part of Windows. Windows looks for these two variables in the executable itself, so this
// file belongs to the executable: in the library the linker would drop it as unused. The names are set by Microsoft.

#include <directx/d3d12.h>

extern "C"
{
    __declspec(dllexport) extern const UINT D3D12SDKVersion = D3D12_SDK_VERSION;
    __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";
}
