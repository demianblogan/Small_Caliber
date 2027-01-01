#include "Gameplay/HitSigns.h"

namespace SmallCaliber::Gameplay
{
    void HitSigns::Add(const HitSign& sign)
    {
        constexpr double Life = 2.0; // In seconds. What draws a sign ends earlier

        std::erase_if(m_signs, [&sign](const HitSign& other) { return sign.time - other.time > Life; });
        m_signs.push_back(sign);
    }

    void HitSigns::Clear() noexcept
    {
        m_signs.clear();
    }

    std::span<const HitSign> HitSigns::GetAll() const noexcept
    {
        return m_signs;
    }
}
