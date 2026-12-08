#pragma once

#include "Core/Sequencer/Pattern.h"

#include <vector>

namespace ATD::Sequencer
{
void clearTrack(Track& track) noexcept;
void rotateTrack(Track& track, int amount) noexcept;
void doubleTrack(Track& track) noexcept;
void randomiseTrack(Track& track, float density, std::uint64_t seed) noexcept;
void euclideanFill(Track& track, int hits, int steps, int rotation) noexcept;

class History
{
public:
    static constexpr std::size_t capacity = 64;

    void remember(int patternIndex, const Pattern& before);
    bool undo(Bank& bank);
    bool redo(Bank& bank);
    void clear() noexcept;

private:
    struct Entry
    {
        int patternIndex;
        Pattern pattern;
    };

    static bool exchange(std::vector<Entry>& from, std::vector<Entry>& to, Bank& bank);

    std::vector<Entry> undoStack;
    std::vector<Entry> redoStack;
};
}
