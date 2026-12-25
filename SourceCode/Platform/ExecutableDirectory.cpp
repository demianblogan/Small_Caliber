#include "Platform/ExecutableDirectory.h"

#include <Windows.h>

#include <string>

namespace SmallCaliber::Platform
{
    std::filesystem::path GetExecutableDirectory()
    {
        // The longest path that Windows allows.
        constexpr DWORD MaxPathLength = 32'768;

        std::wstring path(MaxPathLength, L'\0');
        // nullptr asks for the program itself and not for one of its DLLs. Returns the length, or 0 on failure.
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), MaxPathLength);
        path.resize(length);

        return std::filesystem::path(path).parent_path();
    }
}
