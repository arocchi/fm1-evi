// SPDX-License-Identifier: GPL-3.0-only
// The FM-1's front panel, drawn as in the browser version (web/emu/index.html), and played with the mouse or fingers.
#pragma once

#include <array>
#include <map>

#include <juce_gui_basics/juce_gui_basics.h>

#include "EviProcessor.h"
#include "evi_core.h"

// The panel in its own 1000 x 640 units, scaled to the component.
class FrontPanel : public juce::Component, private juce::Timer {
public:
    explicit FrontPanel(EviProcessor&);
    ~FrontPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

    static constexpr float kW = 1000.0f, kH = 640.0f;

private:
    enum class Kind { none, button, key, knob, master };
    struct Control { Kind kind = Kind::none; int id = 0; juce::Rectangle<float> r; juce::String label; bool black = false; };
    struct Finger { Control on; float y = 0, rest = 0; };

    void timerCallback() override;
    const Control* at(juce::Point<float>) const;
    void press(const Control&, bool down);
    void turn(const Control&, int steps);
    juce::Point<float> units(juce::Point<float> p) const { return p.transformedBy(toUnits_); }
    void redraw(const Control& c) { repaint(c.r.expanded(20).transformedBy(toUnits_.inverted()).toNearestInt()); }

    EviProcessor& proc_;
    std::vector<Control> controls_;                       // the black keys after the white: found first from the end
    std::map<int, Finger> fingers_;                       // by touch: a chord, or a button held with a key
    std::array<float, EVP_NKNOB> angle_{};
    juce::uint32 heldButtons_ = 0, heldKeys_ = 0;
    EviEngine::Lights lights_;
    std::vector<uint16_t> px_, shown_;
    juce::Image screen_{juce::Image::RGB, 240, 240, true};
    juce::AffineTransform toUnits_;
    juce::Typeface::Ptr face_;
};

class EviEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit EviEditor(EviProcessor&);
    ~EviEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;                        // the app's audio line
    void showAudioSettings();
    void useShortBuffer();

    FrontPanel panel_;
    juce::TextButton settings_{"Audio and MIDI"};
    juce::Label audio_;
    [[maybe_unused]] bool app_ = false, shortTried_ = false;
};
