#include "Core/Dsp/Delay.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
void PingPongDelay::prepare(float sampleRate, float maximumSeconds)
{
    const auto capacity = static_cast<std::size_t>(std::ceil(sampleRate * maximumSeconds)) + 1;
    left.assign(capacity, 0.0f);
    right.assign(capacity, 0.0f);
    writeIndex = 0;
    setDelaySamples(delay);
}

void PingPongDelay::setDelaySamples(int samples) noexcept
{
    const auto longest = std::max(1, static_cast<int>(left.size()) - 1);
    delay = std::clamp(samples, 1, longest);
}

void PingPongDelay::setFeedback(float amount) noexcept
{
    feedback = std::clamp(amount, 0.0f, maximumFeedback);
}

StereoSample PingPongDelay::process(StereoSample input) noexcept
{
    if (left.empty())
        return {};

    const auto size = static_cast<int>(left.size());
    const auto readIndex = static_cast<std::size_t>((writeIndex - delay + size) % size);
    const StereoSample output{left[readIndex], right[readIndex]};
    const auto write = static_cast<std::size_t>(writeIndex);

    left[write] = flushDenormal(0.5f * (input.left + input.right) + feedback * output.right);
    right[write] = flushDenormal(feedback * output.left);
    writeIndex = (writeIndex + 1) % size;
    return output;
}

void PingPongDelay::reset() noexcept
{
    std::fill(left.begin(), left.end(), 0.0f);
    std::fill(right.begin(), right.end(), 0.0f);
    writeIndex = 0;
}
}
