// Says what is wrong with the levels in Assets/Levels of the project, see LevelCheck.h. Without a name it checks all of them.
//
//   LevelChecker.exe [name of a level]...
//
// Returns 0 if every level is good.

#include "Core/Files/Path.h"
#include "Core/Files/ProjectDirectory.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelCheck.h"
#include "Gameplay/LevelFile.h"
#include "Platform/ExecutableDirectory.h"

#include <cstdio>
#include <expected>
#include <filesystem>
#include <print>
#include <string>
#include <vector>

namespace
{
    using namespace SmallCaliber;

    bool CheckOneLevel(const std::filesystem::path& directory, const std::string& name)
    {
        const std::expected<Gameplay::Level, std::string> level = Gameplay::LoadLevel(Gameplay::GetLevelPath(directory, name));
        const std::vector<Gameplay::LevelProblem> problems =
            level.has_value() ? Gameplay::CheckLevel(*level) : std::vector{Gameplay::LevelProblem{.message = level.error()}};
        std::println("{}: {}", name, problems.empty() ? "good" : std::to_string(problems.size()) + " to correct");
        for (const Gameplay::LevelProblem& problem : problems)
            std::println("  {}", problem.message);

        return problems.empty();
    }
}

// wmain() and not main(): only wide characters can hold every name.
int wmain(int argumentCount, wchar_t* arguments[])
{
    const std::filesystem::path project = Core::FindProjectDirectory(Platform::GetExecutableDirectory());
    if (project.empty())
    {
        std::println(stderr, "The program has to be in the build folder of the project");
        return 1;
    }

    const std::filesystem::path directory = project / "Assets" / "Levels";
    std::vector<std::string> names;
    for (int index = 1; index < argumentCount; ++index)
        names.push_back(Core::ConvertToUTF8(arguments[index]));

    if (names.empty())
    {
        const std::expected<Gameplay::LevelCatalog, std::string> catalog = Gameplay::LoadLevelCatalog(directory);
        if (!catalog.has_value())
        {
            std::println(stderr, "{}", catalog.error());
            return 1;
        }

        names = catalog->campaign;
        names.append_range(catalog->otherLevels);
    }

    bool areGood = true;
    for (const std::string& name : names)
        areGood = CheckOneLevel(directory, name) && areGood;

    return areGood ? 0 : 1;
}
