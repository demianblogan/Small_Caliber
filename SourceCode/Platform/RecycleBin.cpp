#include "Platform/RecycleBin.h"

#include "Core/Files/Path.h"

#include <Windows.h>
#include <shellapi.h>

#include <format>

namespace SmallCaliber::Platform
{
    std::expected<void, std::string> MoveToRecycleBin(const std::filesystem::path& path)
    {
        // Windows expects a list here. An empty text ends it, so there have to be two zeros, and it knows only backslashes.
        std::wstring paths = std::filesystem::path(path).make_preferred().wstring();
        paths += L'\0';

        // The editor has asked already. Windows asks only if the thing would be gone for good.
        SHFILEOPSTRUCTW operation{
            .wFunc = FO_DELETE,
            .pFrom = paths.c_str(),
            .fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING,
        };
        const int error = SHFileOperationW(&operation);
        if (error != 0 || operation.fAnyOperationsAborted)
            return std::unexpected(
                std::format("{} could not be moved to the recycle bin (error {})", Core::ConvertToUTF8(path), error));

        return {};
    }
}
