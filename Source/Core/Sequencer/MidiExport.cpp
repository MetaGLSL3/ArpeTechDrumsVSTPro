#include "Core/Sequencer/MidiExport.h"

#include <algorithm>
#include <cmath>

namespace ATD::Sequencer
{
namespace
{
constexpr int blockTicks = 256;
constexpr std::size_t blockCapacity = 4096;
constexpr std::uint8_t noteOnStatus = 0x90;
constexpr std::uint8_t noteOffStatus = 0x80;

struct Message
{
    std::int64_t tick;
    std::uint8_t status;
    std::uint8_t note;
    std::uint8_t velocity;
};

void appendBigEndian(std::vector<std::uint8_t>& bytes, std::uint32_t value, int count)
{
    for (int shift = 8 * (count - 1); shift >= 0; shift -= 8)
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
}

void appendVariableLength(std::vector<std::uint8_t>& bytes, std::uint32_t value)
{
    auto buffer = value & 0x7FU;
    while ((value >>= 7) != 0)
        buffer = (buffer << 8) | 0x80U | (value & 0x7FU);
    for (;;)
    {
        bytes.push_back(static_cast<std::uint8_t>(buffer & 0xFFU));
        if ((buffer & 0x80U) == 0)
            return;
        buffer >>= 8;
    }
}

double lengthInQuarters(const Bank& bank, const Song& song, const ExportRequest& request)
{
    const auto patternAt = [&bank](int index) -> const Pattern&
    { return bank[static_cast<std::size_t>(std::clamp(index, 0, patternCount - 1))]; };
    if (!request.wholeSong)
        return patternQuarters(patternAt(request.pattern));

    auto total = 0.0;
    for (int i = 0; i < std::clamp(song.length, 0, songCapacity); ++i)
    {
        const auto& entry = song.entries[static_cast<std::size_t>(i)];
        total += patternQuarters(patternAt(entry.pattern)) * std::clamp(entry.repeats, 1, maximumRepeats);
    }
    return total;
}

std::vector<Message> collectNotes(const Bank& bank, const Song& song, const ExportRequest& request)
{
    Sequencer sequencer;
    sequencer.setSettings(request.settings);
    sequencer.setSongMode(request.wholeSong);
    sequencer.selectPattern(request.pattern);

    const auto tempo = std::clamp(request.tempo, Clock::minimumTempo, Clock::maximumTempo);
    Clock clock;
    clock.prepare(ticksPerQuarter * tempo / 60.0);
    clock.setTempo(tempo);

    const auto total = std::llround(lengthInQuarters(bank, song, request) * ticksPerQuarter);
    std::vector<Event> events(blockCapacity);
    std::vector<Message> notes;
    while (clock.samplePosition() < total)
    {
        const auto count = static_cast<int>(std::min<std::int64_t>(blockTicks, total - clock.samplePosition()));
        const auto found = sequencer.process(bank, song, clock, count, events);
        for (int i = 0; i < found; ++i)
        {
            const auto& event = events[static_cast<std::size_t>(i)];
            const auto note = static_cast<std::uint8_t>(Engine::firstPadNote + event.track);
            const auto velocity = static_cast<std::uint8_t>(
                std::clamp<long>(std::lround(event.velocity * maximumVelocity), 1, maximumVelocity));
            notes.push_back({clock.samplePosition() + event.offset, noteOnStatus, note, velocity});
        }
        clock.advance(count);
    }
    return notes;
}

std::vector<Message> withNoteOffs(const std::vector<Message>& notes)
{
    std::vector<Message> messages;
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        auto end = notes[i].tick + exportedNoteTicks;
        for (auto j = i + 1; j < notes.size() && notes[j].tick < end; ++j)
            if (notes[j].note == notes[i].note)
                end = notes[j].tick;
        messages.push_back(notes[i]);
        messages.push_back({end, noteOffStatus, notes[i].note, 0});
    }
    std::stable_sort(messages.begin(), messages.end(), [](const Message& first, const Message& second)
                     { return first.tick != second.tick ? first.tick < second.tick : first.status < second.status; });
    return messages;
}
}

std::vector<std::uint8_t> exportMidiFile(const Bank& bank, const Song& song, const ExportRequest& request)
{
    const auto tempo = std::clamp(request.tempo, Clock::minimumTempo, Clock::maximumTempo);
    std::vector<std::uint8_t> track{0x00, 0xFF, 0x51, 0x03};
    appendBigEndian(track, static_cast<std::uint32_t>(std::llround(60000000.0 / tempo)), 3);

    std::int64_t previous = 0;
    for (const auto& message : withNoteOffs(collectNotes(bank, song, request)))
    {
        appendVariableLength(track, static_cast<std::uint32_t>(message.tick - previous));
        track.insert(track.end(), {message.status, message.note, message.velocity});
        previous = message.tick;
    }
    track.insert(track.end(), {0x00, 0xFF, 0x2F, 0x00});

    std::vector<std::uint8_t> file{'M', 'T', 'h', 'd'};
    appendBigEndian(file, 6, 4);
    appendBigEndian(file, 0, 2);
    appendBigEndian(file, 1, 2);
    appendBigEndian(file, ticksPerQuarter, 2);
    file.insert(file.end(), {'M', 'T', 'r', 'k'});
    appendBigEndian(file, static_cast<std::uint32_t>(track.size()), 4);
    file.insert(file.end(), track.begin(), track.end());
    return file;
}
}
