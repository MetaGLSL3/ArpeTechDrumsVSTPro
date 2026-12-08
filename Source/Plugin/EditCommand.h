#pragma once

#include "Core/Sequencer/Pattern.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace ATD
{
struct EditCommand
{
    enum class Type
    {
        setStep,
        setTrack,
        clearTrack,
        rotateTrack,
        doubleTrack,
        randomiseTrack,
        euclideanFill,
        previewPad
    };

    Type type{Type::setStep};
    std::uint32_t generation{};
    int pattern{};
    int track{};
    int step{};
    Sequencer::Step value{};
    int length{16};
    Sequencer::Rate rate{Sequencer::Rate::sixteenth};
    Sequencer::Direction direction{Sequencer::Direction::forward};
    bool mute{};
    bool solo{};
    int hits{};
    int rotation{};
    float amount{};
    std::uint64_t seed{};
};

void applyEdit(Sequencer::Bank& bank, const EditCommand& command) noexcept;

class CommandQueue
{
public:
    static constexpr int capacity = 4096;

    bool push(const EditCommand& command) noexcept;
    const EditCommand* front() noexcept;
    void pop() noexcept { fifo.finishedRead(1); }

private:
    juce::AbstractFifo fifo{capacity + 1};
    std::vector<EditCommand> commands = std::vector<EditCommand>(capacity + 1);
};
}
