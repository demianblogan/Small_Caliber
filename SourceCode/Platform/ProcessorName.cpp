#include "Platform/ProcessorName.h"

#include <intrin.h>

#include <array>
#include <cstring>

namespace SmallCaliber::Platform
{
    std::string GetProcessorName()
    {
        // The name has 48 letters at most, and the processor gives them out in three parts of 16.
        constexpr std::array NameParts{0x80000002u, 0x80000003u, 0x80000004u};

        std::string name;
        for (const unsigned int part : NameParts)
        {
            std::array<int, 4> registers{};
            __cpuid(registers.data(), static_cast<int>(part));

            std::array<char, sizeof(registers)> letters{};
            std::memcpy(letters.data(), registers.data(), sizeof(registers));
            for (const char letter : letters)
                if (letter != '\0')
                    name += letter;
        }

        // Some names are filled up with spaces.
        const std::size_t first = name.find_first_not_of(' ');
        const std::size_t last = name.find_last_not_of(' ');

        return first == std::string::npos ? "Unknown" : name.substr(first, last - first + 1);
    }
}
