#pragma once

#include <cstdint>
#include <random>

namespace SmallCaliber::Core
{
    // Gives the same row of random numbers on every computer. The random numbers of the standard library are the same
    // everywhere, but not what it makes of them.
    class RandomGenerator
    {
    public:
        explicit RandomGenerator(std::uint32_t seed = 1)
            : m_engine(seed)
        {}

        float Generate(float low, float high)
        {
            constexpr float Largest = static_cast<float>(std::mt19937::max());

            return low + (high - low) * static_cast<float>(m_engine()) / Largest;
        }

    private:
        std::mt19937 m_engine;
    };
}
