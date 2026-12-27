// SPDX-License-Identifier: GPL-3.0-only
// The plugin and the app: MIDI and audio between the host and EviEngine, and what a project saves.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "EviEngine.h"

class EviProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    EviProcessor();
    ~EviProcessor() override { stopTimer(); }

    const juce::String getName() const override { return JucePlugin_Name; }
    void prepareToPlay(double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }   // the reverb's

    // (the host's program list stays empty: EVI's presets are on its own screen)
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    EviEngine engine;
    juce::AudioParameterFloat* volume = nullptr;           // dB: the panel's MASTER

private:
    void timerCallback() override;                         // the FM-1's screen loop, also with no editor open
    juce::SmoothedValue<float> gain_{1.0f};
    std::vector<EviEngine::Midi> midi_;
    juce::uint32 last_ = 0;
};
