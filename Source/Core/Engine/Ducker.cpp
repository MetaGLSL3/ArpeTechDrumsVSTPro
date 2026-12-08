#include "Core/Engine/Ducker.h"

#include <algorithm>
#include <cmath>

namespace ATD::Engine
{
void Ducker::prepare(float sampleRate) noexcept
{
    rate = sampleRate;
    attackLength = std::max(1, static_cast<int>(std::lround(attackSeconds * rate)));
    reset();
}

void Ducker::setRelease(float seconds) noexcept
{
    releaseLength = std::max(1, static_cast<int>(std::lround(seconds * rate)));
}

void Ducker::trigger() noexcept
{
    startDepth = depth;
    elapsed = 0;
    running = true;
}

float Ducker::next() noexcept
{
    if (!running)
        return 0.0f;

    if (elapsed < attackLength)
    {
        depth = startDepth + (1.0f - startDepth) * static_cast<float>(elapsed + 1) / static_cast<float>(attackLength);
    }
    else
    {
        const auto progress = static_cast<float>(elapsed - attackLength) / static_cast<float>(releaseLength);
        const auto remaining = std::max(0.0f, 1.0f - progress);
        depth = remaining * remaining;
        running = remaining > 0.0f;
    }
    ++elapsed;
    return depth;
}

void Ducker::reset() noexcept
{
    running = false;
    elapsed = 0;
    startDepth = 0.0f;
    depth = 0.0f;
}
}
