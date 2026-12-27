#include "Renderer/PassTime.h"

#include <algorithm>
#include <cassert>

namespace SmallCaliber::Renderer
{
    void AddPassTimes(std::vector<PassTime>& sums, std::span<const PassTime> passes)
    {
        for (const PassTime& pass : passes)
        {
            const auto sum = std::ranges::find(sums, pass.name, &PassTime::name);
            if (sum == sums.end())
                sums.push_back(pass);
            else
                sum->time += pass.time;
        }
    }

    std::vector<PassTime> CalculateAverages(std::vector<PassTime> sums, int frameCount)
    {
        assert(frameCount > 0);

        for (PassTime& sum : sums)
            sum.time /= frameCount;

        return sums;
    }
}
