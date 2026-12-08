#pragma once

#include <array>
#include <optional>

namespace ATD
{
class TapTempo
{
public:
    std::optional<double> tap(double milliseconds) noexcept
    {
        if (count > 0 && (milliseconds - last > resetMilliseconds || milliseconds <= last))
            count = 0;
        if (count > 0)
            intervals[static_cast<std::size_t>((count - 1) % memory)] = milliseconds - last;
        last = milliseconds;
        ++count;
        if (count < 2)
            return std::nullopt;
        const auto used = count - 1 < memory ? count - 1 : memory;
        auto total = 0.0;
        for (int i = 0; i < used; ++i)
            total += intervals[static_cast<std::size_t>(i)];
        return 60000.0 * used / total;
    }

private:
    static constexpr int memory = 4;
    static constexpr double resetMilliseconds = 2000.0;

    std::array<double, memory> intervals{};
    double last{};
    int count{};
};
}
