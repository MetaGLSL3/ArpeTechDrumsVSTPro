#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <type_traits>

namespace ATD
{
template <typename Value>
class TripleBuffer
{
    static_assert(std::is_trivially_copyable_v<Value>);

public:
    void write(const Value& value) noexcept
    {
        slots[back] = value;
        back = static_cast<std::uint8_t>(middle.exchange(static_cast<std::uint8_t>(back | fresh)) & indexMask);
    }

    bool read(Value& value) noexcept
    {
        const auto updated = (middle.load() & fresh) != 0;
        if (updated)
            front = static_cast<std::uint8_t>(middle.exchange(front) & indexMask);
        value = slots[front];
        return updated;
    }

private:
    static constexpr std::uint8_t indexMask = 3;
    static constexpr std::uint8_t fresh = 4;

    std::array<Value, 3> slots{};
    std::atomic<std::uint8_t> middle{1};
    std::uint8_t back{0};
    std::uint8_t front{2};
};
}
