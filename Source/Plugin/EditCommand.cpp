#include "Plugin/EditCommand.h"

#include "Core/Sequencer/Editing.h"

namespace ATD
{
void applyEdit(Sequencer::Bank& bank, const EditCommand& command) noexcept
{
    using Type = EditCommand::Type;
    if (command.type == Type::previewPad || command.pattern < 0 || command.pattern >= Sequencer::patternCount ||
        command.track < 0 || command.track >= Sequencer::trackCount)
        return;

    auto& track = bank[static_cast<std::size_t>(command.pattern)].tracks[static_cast<std::size_t>(command.track)];
    switch (command.type)
    {
        case Type::setStep:
            if (command.step >= 0 && command.step < Sequencer::maximumSteps)
                track.steps[static_cast<std::size_t>(command.step)] = command.value;
            break;
        case Type::setTrack:
            track.length = juce::jlimit(1, Sequencer::maximumSteps, command.length);
            track.rate = command.rate;
            track.direction = command.direction;
            track.mute = command.mute;
            track.solo = command.solo;
            break;
        case Type::clearTrack: Sequencer::clearTrack(track); break;
        case Type::rotateTrack: Sequencer::rotateTrack(track, command.rotation); break;
        case Type::doubleTrack: Sequencer::doubleTrack(track); break;
        case Type::randomiseTrack: Sequencer::randomiseTrack(track, command.amount, command.seed); break;
        case Type::euclideanFill:
            Sequencer::euclideanFill(track, command.hits, command.length, command.rotation);
            break;
        case Type::previewPad: break;
    }
}

bool CommandQueue::push(const EditCommand& command) noexcept
{
    const auto scope = fifo.write(1);
    if (scope.blockSize1 == 0)
        return false;
    commands[static_cast<std::size_t>(scope.startIndex1)] = command;
    return true;
}

const EditCommand* CommandQueue::front() noexcept
{
    int start1 = 0;
    int size1 = 0;
    int start2 = 0;
    int size2 = 0;
    fifo.prepareToRead(1, start1, size1, start2, size2);
    return size1 > 0 ? &commands[static_cast<std::size_t>(start1)] : nullptr;
}
}
