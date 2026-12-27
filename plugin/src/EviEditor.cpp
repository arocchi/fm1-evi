// SPDX-License-Identifier: GPL-3.0-only
#include "EviEditor.h"

#include <BinaryData.h>

#if JUCE_ANDROID
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace {
// web/emu/index.html's colours
const juce::Colour kBody(0xff3a3d42), kTray(0xff26282c), kWhite(0xffd9dadc), kBlack(0xffc9cacd), kKnob(0xff1f2124), kButton(0xff2e3135),
    kLabel(0xffe8e8ea), kLit(0xfff28a5a), kLitText(0xff2a140a);
constexpr int kWhites[] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
constexpr int kBlacks[] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
constexpr int kBlackAfter[] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
const char* const kButtons[] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
const juce::Rectangle<float> kScreen(318, 62, 200, 200);
}

FrontPanel::FrontPanel(EviProcessor& p) : proc_(p) {
    face_ = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
    auto knob = [this](float x, float y, float r, const char* label, int role) {
        controls_.push_back({role < 0 ? Kind::master : Kind::knob, role, juce::Rectangle<float>(2 * r, 2 * r).withCentre({x, y}), label});
    };
    knob(105, 100, 24, "MASTER", -1);
    knob(215, 100, 24, "SELECT", 0);
    knob(105, 205, 24, "PRESETS", 2);
    knob(215, 205, 24, "ALGORITHM", 1);
    static const char* const numbered[] = {"KNOB1", "KNOB2", "KNOB3", "KNOB4"};
    for (int i = 0; i < 4; ++i) knob(610.0f + float(i) * 104.0f, 100, 22, numbered[i], 3 + i);
    for (int i = 0; i < 12; ++i)
        controls_.push_back({Kind::button, i, {582.0f + float(i % 6) * 63.0f, i < 6 ? 174.0f : 236.0f, 54, 48}, kButtons[i]});
    controls_.push_back({Kind::button, 12, {72, 268, 82, 38}, kButtons[12]});
    controls_.push_back({Kind::button, 13, {170, 268, 82, 38}, kButtons[13]});
    const float x0 = 36, y0 = 340, w = 928, h = 270, pitch = (w - 24) / 16, kw = pitch * 0.78f;
    for (int i = 0; i < 16; ++i)
        controls_.push_back({Kind::key, kWhites[i], {x0 + 12 + float(i) * pitch + (pitch - kw) / 2, y0 + h * 0.43f, kw, h * 0.52f}, {}});
    for (int i = 0; i < 11; ++i)
        controls_.push_back({Kind::key, kBlacks[i], {x0 + 12 + float(kBlackAfter[i] + 1) * pitch - kw / 2, y0 + h * 0.06f, kw, h * 0.33f}, {}, true});
    setOpaque(false);
    startTimerHz(60);
}

FrontPanel::~FrontPanel() {
    stopTimer();
    for (auto& [id, f] : fingers_) press(f.on, false);    // nothing stays held with the window gone
}

void FrontPanel::resized() {
    const auto r = getLocalBounds().toFloat();
    const float s = juce::jmax(0.01f, juce::jmin(r.getWidth() / kW, r.getHeight() / kH));
    toUnits_ = juce::AffineTransform::scale(s).translated((r.getWidth() - kW * s) / 2, (r.getHeight() - kH * s) / 2).inverted();
}

void FrontPanel::paint(juce::Graphics& g) {
    g.addTransform(toUnits_.inverted());
    auto text = [&](const juce::String& s, float x, float y, float size, juce::Colour c) {   // y: the baseline
        g.setColour(c);
        g.setFont(juce::Font(juce::FontOptions(face_).withPointHeight(size)).withExtraKerningFactor(0.05f));
        g.drawSingleLineText(s, juce::roundToInt(x), juce::roundToInt(y), juce::Justification::horizontallyCentred);
    };
    auto round = [&](juce::Rectangle<float> r, float corner, juce::Colour c) { g.setColour(c); g.fillRoundedRectangle(r, corner); };
    round({4, 4, 992, 632}, 44, kBody);
    round({58, 258, 210, 58}, 14, kTray);
    round({300, 44, 236, 236}, 26, juce::Colour(0xff111214));
    round({568, 160, 400, 140}, 18, kTray);
    round({36, 340, 928, 270}, 18, kTray);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(screen_, kScreen, juce::RectanglePlacement::stretchToFit);

    for (const auto& c : controls_) {
        const auto mid = c.r.getCentre();
        if (c.kind == Kind::knob || c.kind == Kind::master) {
            const float r = c.r.getWidth() / 2;
            const float a = c.kind == Kind::master ? juce::degreesToRadians(-135.0f + 270.0f * proc_.volume->convertTo0to1(proc_.volume->get()))
                                                   : angle_[size_t(c.id)];
            g.setColour(kTray);
            g.fillEllipse(c.r.expanded(5));
            g.setColour(kKnob);
            g.fillEllipse(c.r);
            g.setColour(juce::Colour(0xff44474c));
            g.drawEllipse(c.r, 2);
            juce::Path p;
            p.addRoundedRectangle(-1.5f, -r + 4, 3, 12, 1.5f);
            g.setColour(kLabel);
            g.fillPath(p, juce::AffineTransform::rotation(a).translated(mid));
            text(c.label, mid.x, mid.y - r - 12, 17, kLabel);
        } else if (c.kind == Kind::button) {
            const bool lit = (lights_.buttons >> c.id & 1u) != 0, held = (heldButtons_ >> c.id & 1u) != 0;
            round(c.r, 9, lit ? kLit : kButton);
            g.setColour(held ? kLit : juce::Colour(0xff4a4d52));
            g.drawRoundedRectangle(c.r, 9, held ? 3.0f : 1.5f);
            const auto ink = lit ? kLitText : kLabel;
            if (c.label == "PLAY") {
                text("PLAY", mid.x, mid.y - 1, 12, ink);
                text("STOP", mid.x, mid.y + 12, 12, ink);
            } else
                text(c.label, mid.x, mid.y + 5, 15, ink);
        } else {
            const bool lit = (lights_.keys >> c.id & 1u) != 0, dim = (lights_.dimKeys >> c.id & 1u) != 0, held = (heldKeys_ >> c.id & 1u) != 0;
            const auto colour = c.black ? (lit ? juce::Colour(0xff4cc3b6) : dim ? juce::Colour(0xff2f5f5a) : kBlack)
                                        : (lit ? juce::Colour(0xfff6b48e) : dim ? juce::Colour(0xfff9dccb) : kWhite);
            round(c.r, c.r.getWidth() / 2, colour);
            if (held) { g.setColour(kLit); g.drawRoundedRectangle(c.r, c.r.getWidth() / 2, 3); }
        }
    }
}

void FrontPanel::timerCallback() {
    const auto l = proc_.engine.screen(px_);
    const auto redrawChanged = [this](juce::uint32 change, Kind k) {
        for (const auto& c : controls_)
            if (c.kind == k && (change >> c.id & 1u)) redraw(c);
    };
    const auto before = lights_;
    lights_ = l;
    redrawChanged(before.buttons ^ l.buttons, Kind::button);
    redrawChanged((before.keys ^ l.keys) | (before.dimKeys ^ l.dimKeys), Kind::key);
    if (px_ == shown_) return;
    shown_ = px_;
    {
        juce::Image::BitmapData d(screen_, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 240; ++x) {
                const int v = px_[size_t(y * 240 + x)];
                d.setPixelColour(x, y, juce::Colour(juce::uint8((v >> 11 & 31) * 255 / 31), juce::uint8((v >> 5 & 63) * 255 / 63), juce::uint8((v & 31) * 255 / 31)));
            }
    }
    repaint(kScreen.transformedBy(toUnits_.inverted()).getSmallestIntegerContainer());
}

const FrontPanel::Control* FrontPanel::at(juce::Point<float> p) const {
    for (auto c = controls_.rbegin(); c != controls_.rend(); ++c)
        if (c->r.expanded(c->kind == Kind::knob || c->kind == Kind::master ? 14.0f : 3.0f).contains(p)) return &*c;
    return nullptr;
}

void FrontPanel::press(const Control& c, bool down) {
    auto set = [down](juce::uint32& bits, int id) { bits = down ? bits | 1u << id : bits & ~(1u << id); };
    if (c.kind == Kind::button) { set(heldButtons_, c.id); proc_.engine.button(c.id, down); redraw(c); }
    if (c.kind == Kind::key) { set(heldKeys_, c.id); proc_.engine.key(c.id, down); redraw(c); }
    if (c.kind == Kind::master) { if (down) proc_.volume->beginChangeGesture(); else proc_.volume->endChangeGesture(); }
}

void FrontPanel::turn(const Control& c, int steps) {
    if (c.kind == Kind::master)
        proc_.volume->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, proc_.volume->convertTo0to1(proc_.volume->get()) + float(steps) * 0.01f));
    else if (c.kind == Kind::knob) {
        proc_.engine.knob(c.id, steps);
        angle_[size_t(c.id)] += float(steps) * 0.26f;
    } else
        return;
    redraw(c);
}

void FrontPanel::mouseDown(const juce::MouseEvent& e) {
    if (const auto* c = at(units(e.position))) {
        fingers_[e.source.getIndex()] = {*c, e.position.y, 0};
        press(*c, true);
    }
}

void FrontPanel::mouseDrag(const juce::MouseEvent& e) {
    const auto f = fingers_.find(e.source.getIndex());
    if (f == fingers_.end()) return;
    auto& [on, y, rest] = f->second;
    if (on.kind == Kind::key) {                            // a slide over the keys plays them
        const auto* c = at(units(e.position));
        if (c && c->kind == Kind::key && c->id != on.id) {
            press(*c, true);                               // (the new one first: legato)
            press(on, false);
            on = *c;
        }
        return;
    }
    rest += y - e.position.y;
    y = e.position.y;
    const float step = on.kind == Kind::master ? 3.0f : 7.0f;
    const int n = int(rest / step);
    if (n != 0) { rest -= float(n) * step; turn(on, n); }
}

void FrontPanel::mouseUp(const juce::MouseEvent& e) {
    const auto f = fingers_.find(e.source.getIndex());
    if (f == fingers_.end()) return;
    press(f->second.on, false);
    fingers_.erase(f);
}

void FrontPanel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (const auto* c = at(units(e.position)); c && w.deltaY != 0.0f && !w.isInertial) turn(*c, w.deltaY > 0 ? 1 : -1);
}

void FrontPanel::mouseDoubleClick(const juce::MouseEvent& e) {
    if (const auto* c = at(units(e.position)); c && c->kind == Kind::master) {
        proc_.volume->setValueNotifyingHost(proc_.volume->convertTo0to1(0.0f));
        redraw(*c);
    }
}

// ---- the window -------------------------------------------------------------------------------

EviEditor::EviEditor(EviProcessor& p) : AudioProcessorEditor(&p), panel_(p) {
    addAndMakeVisible(panel_);
#if JUCE_ANDROID
    app_ = juce::StandalonePluginHolder::getInstance() != nullptr;
#endif
    if (app_) {
        addAndMakeVisible(settings_);
        addAndMakeVisible(audio_);
        audio_.setColour(juce::Label::textColourId, juce::Colours::white.withAlpha(0.7f));
        audio_.setMinimumHorizontalScale(0.6f);
        settings_.onClick = [this] { showAudioSettings(); };
        juce::Desktop::setScreenSaverEnabled(false);       // a phone being played by a wind controller is not touched
        startTimer(500);
    }
    setResizable(true, true);
    setResizeLimits(400, 256, 3000, 1920);
    if (!app_) getConstrainer()->setFixedAspectRatio(double(FrontPanel::kW / FrontPanel::kH));
    setSize(900, 576);
}

EviEditor::~EviEditor() { stopTimer(); }

void EviEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff1b1c1f)); }

void EviEditor::resized() {
    auto r = getLocalBounds();
    if (app_) {
        if (const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds())) r = d->safeAreaInsets.subtractedFrom(r);
        auto top = r.removeFromTop(40).reduced(6, 4);
        settings_.setBounds(top.removeFromRight(130));
        audio_.setBounds(top);
    }
    panel_.setBounds(r);
}

// JUCE starts Android's audio with a buffer of about 40 ms. The first time, take a short one instead: two of the
// phone's own bursts. (Audio and MIDI changes it; what is chosen there is kept.)
void EviEditor::useShortBuffer() {
#if JUCE_ANDROID
    auto* holder = juce::StandalonePluginHolder::getInstance();
    auto* device = holder ? holder->deviceManager.getCurrentAudioDevice() : nullptr;
    if (!device || shortTried_) return;
    shortTried_ = true;
    auto* saved = holder->settings.get();
    if (saved && saved->getBoolValue("shortBuffer")) return;
    const auto sizes = device->getAvailableBufferSizes();
    if (sizes.isEmpty()) return;
    int size = sizes.getFirst();
    if (sizes.size() > 1 && sizes[1] == 2 * size) size = sizes[1];   // (they come in whole bursts, from the fewest allowed)
    auto setup = holder->deviceManager.getAudioDeviceSetup();
    setup.bufferSize = size;
    if (holder->deviceManager.setAudioDeviceSetup(setup, true).isEmpty() && saved) saved->setValue("shortBuffer", true);
    holder->saveAudioDeviceState();
#endif
}

void EviEditor::timerCallback() {
#if JUCE_ANDROID
    useShortBuffer();
    auto* holder = juce::StandalonePluginHolder::getInstance();
    auto* d = holder ? holder->deviceManager.getCurrentAudioDevice() : nullptr;
    if (!d) { audio_.setText("No audio output", juce::dontSendNotification); return; }
    const double rate = d->getCurrentSampleRate();
    auto ms = [rate](int n) { return juce::String(1000.0 * n / rate, 1) + " ms"; };
    int midi = 0;
    for (const auto& m : juce::MidiInput::getAvailableDevices()) midi += holder->deviceManager.isMidiInputDeviceEnabled(m.identifier) ? 1 : 0;
    audio_.setText("Buffer " + ms(d->getCurrentBufferSizeSamples()) + ", output delay " + ms(d->getOutputLatencyInSamples())
                       + " (as Android reports it), dropouts " + juce::String(juce::jmax(0, d->getXRunCount())) + ", MIDI inputs " + juce::String(midi),
                   juce::dontSendNotification);
#endif
}

void EviEditor::showAudioSettings() {
#if JUCE_ANDROID
    auto* holder = juce::StandalonePluginHolder::getInstance();
    if (!holder) return;
    auto content = std::make_unique<juce::AudioDeviceSelectorComponent>(holder->deviceManager, 0, 0, 2, 2, true, false, true, false);
    content->setSize(juce::jmin(500, getWidth() - 20), juce::jmin(450, getHeight() - 60));
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(content.release());
    o.dialogTitle = "Audio and MIDI";
    o.dialogBackgroundColour = getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId);
    o.useNativeTitleBar = false;                           // (Android draws none: JUCE's own has the close button)
    o.resizable = false;
    if (auto* w = o.launchAsync())
        juce::ModalComponentManager::getInstance()->attachCallback(w, juce::ModalCallbackFunction::create([](int) {
            if (auto* h = juce::StandalonePluginHolder::getInstance()) h->saveAudioDeviceState();
        }));
#endif
}
