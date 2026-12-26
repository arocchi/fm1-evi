// SPDX-License-Identifier: GPL-3.0-only
#include "EviProcessor.h"

#include "EviEditor.h"

EviProcessor::EviProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    // (a released id never changes: automation hangs on it)
    addParameter(volume = new juce::AudioParameterFloat(juce::ParameterID{"volume", 1}, "Volume",
                                                         juce::NormalisableRange<float>(-40.0f, 12.0f, 0.1f), 0.0f,
                                                         juce::AudioParameterFloatAttributes().withLabel("dB")));
    midi_.reserve(1024);
    last_ = juce::Time::getMillisecondCounter();
    startTimerHz(60);
}

void EviProcessor::timerCallback() {
    const auto now = juce::Time::getMillisecondCounter();
    const auto ms = juce::jlimit<juce::uint32>(0, 100, now - last_);
    last_ = now;
    if (ms > 0) engine.tick(ms);
}

void EviProcessor::prepareToPlay(double rate, int block) {
    engine.prepare(rate, juce::jmax(1, block));
    setLatencySamples(juce::roundToInt(engine.latency()));
    gain_.reset(rate, 0.02);
    gain_.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(volume->get()));
}

void EviProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    midi_.clear();
    for (const auto m : midi)
        if (m.numBytes >= 2 && m.numBytes <= 3 && midi_.size() < midi_.capacity())
            midi_.push_back({m.samplePosition, m.data[0], m.data[1], m.numBytes > 2 ? m.data[2] : juce::uint8(0)});
    midi.clear();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    engine.render(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(), midi_.data(), int(midi_.size()));
    gain_.setTargetValue(juce::Decibels::decibelsToGain(volume->get()));
    gain_.applyGain(buffer, buffer.getNumSamples());
}

// what the FM-1 keeps in flash (the sound being played, the player's presets, the rig), as it stores it: the
// firmware reads its own older formats, so projects keep opening
void EviProcessor::getStateInformation(juce::MemoryBlock& out) {
    juce::XmlElement x("EVI");
    x.setAttribute("volume", volume->get());
    int id = 0;
    for (const auto& o : engine.save()) {
        if (!o.empty()) {
            auto* e = x.createNewChildElement("Object");
            e->setAttribute("id", id);
            e->setAttribute("data", juce::Base64::toBase64(o.data(), o.size()));
        }
        ++id;
    }
    copyXmlToBinary(x, out);
}

void EviProcessor::setStateInformation(const void* data, int size) {
    const auto x = getXmlFromBinary(data, size);
    if (!x || !x->hasTagName("EVI")) return;
    EviEngine::Objects objects;
    for (auto* e : x->getChildWithTagNameIterator("Object")) {
        const int id = e->getIntAttribute("id", -1);
        juce::MemoryOutputStream b;
        if (id < 0 || id > 63 || !juce::Base64::convertFromBase64(b, e->getStringAttribute("data"))) continue;
        if (objects.size() <= size_t(id)) objects.resize(size_t(id) + 1);
        const auto* p = static_cast<const uint8_t*>(b.getData());
        objects[size_t(id)].assign(p, p + b.getDataSize());
    }
    engine.load(objects);
    volume->setValueNotifyingHost(volume->convertTo0to1(float(x->getDoubleAttribute("volume", 0.0))));
}

juce::AudioProcessorEditor* EviProcessor::createEditor() { return new EviEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EviProcessor(); }
