#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
class Blk73Processor;
// Temporary generic editor; replaced by the vector UI in Task 5.
class Blk73Editor final : public juce::GenericAudioProcessorEditor {
public:
    explicit Blk73Editor(juce::AudioProcessor& p) : GenericAudioProcessorEditor(p) {}
};
