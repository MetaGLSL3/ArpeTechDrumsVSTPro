#include "Core/Sequencer/Editing.h"

#include "Core/Dsp/Random.h"

#include <algorithm>

namespace ATD::Sequencer
{
namespace
{
constexpr int lowestRandomVelocity = 64;

int usedLength(const Track& track) noexcept
{
    return std::clamp(track.length, 1, maximumSteps);
}
}

void clearTrack(Track& track) noexcept
{
    track.steps.fill(Step{});
}

void rotateTrack(Track& track, int amount) noexcept
{
    const auto length = usedLength(track);
    const auto shift = ((amount % length) + length) % length;
    std::rotate(track.steps.begin(), track.steps.begin() + (length - shift), track.steps.begin() + length);
}

void doubleTrack(Track& track) noexcept
{
    const auto length = usedLength(track);
    if (length * 2 > maximumSteps)
        return;
    std::copy_n(track.steps.begin(), length, track.steps.begin() + length);
    track.length = length * 2;
}

void randomiseTrack(Track& track, float density, std::uint64_t seed) noexcept
{
    Dsp::Random random{seed};
    clearTrack(track);
    for (int i = 0; i < usedLength(track); ++i)
    {
        auto& step = track.steps[static_cast<std::size_t>(i)];
        step.on = random.nextUnit() < density;
        const auto range = static_cast<float>(maximumVelocity - lowestRandomVelocity);
        step.velocity = static_cast<std::uint8_t>(lowestRandomVelocity + static_cast<int>(random.nextUnit() * range));
    }
}

void euclideanFill(Track& track, int hits, int steps, int rotation) noexcept
{
    const auto length = std::clamp(steps, 1, maximumSteps);
    const auto count = std::clamp(hits, 0, length);
    clearTrack(track);
    track.length = length;
    for (int i = 0; i < length; ++i)
        track.steps[static_cast<std::size_t>(i)].on = (i * count) % length < count;
    rotateTrack(track, rotation);
}

void History::remember(int patternIndex, const Pattern& before)
{
    if (undoStack.size() == capacity)
        undoStack.erase(undoStack.begin());
    undoStack.push_back({patternIndex, before});
    redoStack.clear();
}

bool History::exchange(std::vector<Entry>& from, std::vector<Entry>& to, Bank& bank)
{
    if (from.empty())
        return false;
    const auto index = from.back().patternIndex;
    auto& target = bank[static_cast<std::size_t>(index)];
    to.push_back({index, target});
    target = from.back().pattern;
    from.pop_back();
    return true;
}

bool History::undo(Bank& bank)
{
    return exchange(undoStack, redoStack, bank);
}

bool History::redo(Bank& bank)
{
    return exchange(redoStack, undoStack, bank);
}

void History::clear() noexcept
{
    undoStack.clear();
    redoStack.clear();
}
}
