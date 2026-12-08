#include "Core/Sequencer/Sequencer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

namespace ATD::Sequencer
{
namespace
{
constexpr double marginQuarters = 1.5;
constexpr double gridTolerance = 1.0e-9;
constexpr double forever = std::numeric_limits<double>::max();
constexpr double humanizeSeconds = 0.01;
constexpr double humanizeVelocity = 12.0;
constexpr int accentBoost = 27;

enum class Draw : std::uint64_t
{
    probability,
    direction,
    timing,
    velocity
};

std::uint64_t mixBits(std::uint64_t value) noexcept
{
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

std::uint64_t hashOf(std::uint64_t seed, int pattern, int track, int step, std::int64_t loop, Draw draw) noexcept
{
    auto hash = mixBits(seed);
    for (const auto part : {static_cast<std::uint64_t>(pattern), static_cast<std::uint64_t>(track),
                            static_cast<std::uint64_t>(step), static_cast<std::uint64_t>(loop),
                            static_cast<std::uint64_t>(draw)})
        hash = mixBits(hash ^ part);
    return hash;
}

double bipolar(std::uint64_t hash) noexcept
{
    return static_cast<double>(hash >> 11) * 0x1.0p-52 - 1.0;
}

bool passes(Condition condition, std::int64_t loop, bool fill) noexcept
{
    switch (condition)
    {
        case Condition::firstOfTwo: return loop % 2 == 0;
        case Condition::secondOfTwo: return loop % 2 == 1;
        case Condition::firstOfFour: return loop % 4 == 0;
        case Condition::fourthOfFour: return loop % 4 == 3;
        case Condition::fill: return fill;
        case Condition::notFill: return !fill;
        case Condition::always: break;
    }
    return true;
}

struct Position
{
    int step;
    std::int64_t loop;
};

Position locate(const Track& track, std::int64_t index, std::uint64_t seed, int pattern, int trackNumber) noexcept
{
    const std::int64_t length = std::clamp(track.length, 1, maximumSteps);
    switch (track.direction)
    {
        case Direction::reverse:
            return {static_cast<int>(length - 1 - index % length), index / length};
        case Direction::pingPong:
        {
            const auto period = std::max<std::int64_t>(1, 2 * length - 2);
            const auto phase = index % period;
            return {static_cast<int>(phase < length ? phase : period - phase), index / period};
        }
        case Direction::random:
        {
            const auto hash = hashOf(seed, pattern, trackNumber, 0, index, Draw::direction);
            return {static_cast<int>(hash % static_cast<std::uint64_t>(length)), index / length};
        }
        case Direction::forward:
            break;
    }
    return {static_cast<int>(index % length), index / length};
}
}

void Sequencer::selectPattern(int index) noexcept
{
    current = std::clamp(index, 0, patternCount - 1);
    audible = current;
    queued = -1;
}

void Sequencer::commitQueued() noexcept
{
    if (queued >= 0)
        selectPattern(queued);
}

void Sequencer::queuePattern(int index, double nowQuarters, Quantize quantize) noexcept
{
    const auto grid = quantize == Quantize::step ? 0.25 : quantize == Quantize::beat ? 1.0 : 4.0;
    if (queued >= 0 && nowQuarters >= switchQuarters)
        commitQueued();
    queued = std::clamp(index, 0, patternCount - 1);
    switchQuarters = std::ceil(nowQuarters / grid - gridTolerance) * grid;
}

void Sequencer::generate(const Pattern& pattern, const Segment& segment, const Window& window,
                         std::span<Event> output, int& count) const noexcept
{
    const auto spq = window.samplesPerQuarter;
    const auto from = static_cast<double>(window.first) / spq - marginQuarters;
    const auto to = static_cast<double>(window.last) / spq + marginQuarters;
    const auto anySolo = std::any_of(pattern.tracks.begin(), pattern.tracks.end(),
                                     [](const Track& track) { return track.solo; });
    const auto swingRatio = std::clamp(static_cast<double>(settings.swingPercent), 50.0, 75.0) / 50.0 - 1.0;
    const auto human = std::clamp(static_cast<double>(settings.humanize), 0.0, 1.0);
    const auto earliest = std::llround(std::max(segment.begin, 0.0) * spq);

    for (int trackNumber = 0; trackNumber < trackCount; ++trackNumber)
    {
        const auto& track = pattern.tracks[static_cast<std::size_t>(trackNumber)];
        if (track.mute || (anySolo && !track.solo))
            continue;

        const auto length = stepQuarters(track.rate);
        const auto firstIndex =
            std::max<std::int64_t>(0, static_cast<std::int64_t>(std::floor((from - segment.origin) / length)));
        for (auto index = firstIndex;; ++index)
        {
            const auto nominal = segment.origin + static_cast<double>(index) * length;
            if (nominal >= to || nominal >= segment.end - gridTolerance)
                break;
            if (nominal < segment.begin - gridTolerance)
                continue;

            const auto position = locate(track, index, settings.seed, segment.pattern, trackNumber);
            const auto& step = track.steps[static_cast<std::size_t>(position.step)];
            if (!step.on || !passes(step.condition, position.loop, settings.fill))
                continue;
            const auto draw = [&](Draw kind)
            { return hashOf(settings.seed, segment.pattern, trackNumber, position.step, position.loop, kind); };
            if (draw(Draw::probability) % 100 >= step.probability)
                continue;

            const auto swing = index % 2 != 0 ? swingRatio : 0.0;
            const auto shift = (swing + std::clamp<int>(step.microTiming, -50, 50) / 100.0) * length;
            const auto jitter = human * humanizeSeconds * window.sampleRate * bipolar(draw(Draw::timing));
            const auto start = (nominal + shift) * spq + jitter;
            const auto loudness = std::clamp(
                step.velocity + (step.accent ? accentBoost : 0) +
                    static_cast<int>(std::lround(human * humanizeVelocity * bipolar(draw(Draw::velocity)))),
                1, maximumVelocity);
            const auto ratchets = std::clamp<int>(step.ratchet, 1, maximumRatchet);

            for (int ratchet = 0; ratchet < ratchets; ++ratchet)
            {
                const auto sample = std::max<std::int64_t>(
                    earliest, std::llround(start + ratchet * length * spq / ratchets));
                if (sample < window.first || sample >= window.last || count >= static_cast<int>(output.size()))
                    continue;
                output[static_cast<std::size_t>(count++)] = {static_cast<int>(sample - window.first), trackNumber,
                                                             static_cast<float>(loudness) / maximumVelocity,
                                                             step.locks};
            }
        }
    }
}

void Sequencer::generateSong(const Bank& bank, const Song& song, const Window& window, std::span<Event> output,
                             int& count) const noexcept
{
    const auto entries = std::clamp(song.length, 0, songCapacity);
    const auto patternOf = [&song](int entry)
    { return std::clamp(song.entries[static_cast<std::size_t>(entry)].pattern, 0, patternCount - 1); };
    const auto repeatsOf = [&song](int entry)
    { return std::clamp(song.entries[static_cast<std::size_t>(entry)].repeats, 1, maximumRepeats); };
    const auto durationOf = [&](int entry)
    { return patternQuarters(bank[static_cast<std::size_t>(patternOf(entry))]) * repeatsOf(entry); };

    auto total = 0.0;
    for (int entry = 0; entry < entries; ++entry)
        total += durationOf(entry);
    if (total <= 0.0)
        return;

    const auto from = static_cast<double>(window.first) / window.samplesPerQuarter - marginQuarters;
    const auto to = static_cast<double>(window.last) / window.samplesPerQuarter + marginQuarters;
    auto songStart = std::floor(std::max(from, 0.0) / total) * total;
    for (; songStart < to; songStart += total)
    {
        auto start = songStart;
        for (int entry = 0; entry < entries && start < to; ++entry)
        {
            const auto end = start + durationOf(entry);
            if (end > from)
                generate(bank[static_cast<std::size_t>(patternOf(entry))], {patternOf(entry), start, start, end},
                         window, output, count);
            start = end;
        }
    }
}

int Sequencer::playhead(const Bank& bank, const Song& song, double quarters,
                        std::array<int, trackCount>& steps) const noexcept
{
    auto index = audible;
    auto local = std::max(quarters, 0.0);

    if (songMode)
    {
        const auto entries = std::clamp(song.length, 0, songCapacity);
        const auto patternOf = [&song](int entry)
        { return std::clamp(song.entries[static_cast<std::size_t>(entry)].pattern, 0, patternCount - 1); };
        const auto durationOf = [&](int entry)
        {
            return patternQuarters(bank[static_cast<std::size_t>(patternOf(entry))]) *
                   std::clamp(song.entries[static_cast<std::size_t>(entry)].repeats, 1, maximumRepeats);
        };
        auto total = 0.0;
        for (int entry = 0; entry < entries; ++entry)
            total += durationOf(entry);
        if (total <= 0.0)
        {
            steps.fill(-1);
            return index;
        }
        local = std::fmod(local, total);
        for (int entry = 0; entry < entries; ++entry)
        {
            index = patternOf(entry);
            if (local < durationOf(entry))
                break;
            local -= durationOf(entry);
        }
    }

    const auto& pattern = bank[static_cast<std::size_t>(index)];
    for (int number = 0; number < trackCount; ++number)
    {
        const auto& track = pattern.tracks[static_cast<std::size_t>(number)];
        const auto position = static_cast<std::int64_t>(std::floor(local / stepQuarters(track.rate)));
        steps[static_cast<std::size_t>(number)] = locate(track, position, settings.seed, index, number).step;
    }
    return index;
}

int Sequencer::process(const Bank& bank, const Song& song, const Clock& clock, int sampleCount,
                       std::span<Event> output) noexcept
{
    const Window window{clock.samplePosition(), clock.samplePosition() + sampleCount, clock.samplesPerQuarter(),
                        clock.rate()};
    auto count = 0;

    if (songMode)
    {
        generateSong(bank, song, window, output, count);
    }
    else
    {
        const auto from = static_cast<double>(window.first) / window.samplesPerQuarter;
        if (queued >= 0 && from - marginQuarters >= switchQuarters)
            selectPattern(queued);

        const auto end = queued >= 0 ? switchQuarters : forever;
        generate(bank[static_cast<std::size_t>(current)], {current, 0.0, 0.0, end}, window, output, count);
        if (queued >= 0)
            generate(bank[static_cast<std::size_t>(queued)], {queued, 0.0, switchQuarters, forever}, window, output,
                     count);
        const auto reached = static_cast<double>(window.last) / window.samplesPerQuarter > switchQuarters;
        audible = queued >= 0 && reached ? queued : current;
    }

    std::sort(output.begin(), output.begin() + count, [](const Event& first, const Event& second)
              { return std::tie(first.offset, first.track, first.velocity) <
                       std::tie(second.offset, second.track, second.velocity); });
    return count;
}
}
