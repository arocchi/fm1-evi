// SPDX-License-Identifier: GPL-3.0-only
// EviEngine -- one EVI (core/evi_core.h) at the host's sample rate, for two threads. No JUCE.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "RateConverter.h"

class EviEngine {
public:
    EviEngine();

    // The audio thread (prepare: while it is stopped).
    struct Midi { int at; uint8_t st, d1, d2; };         // at: its frame in the block
    void prepare(double hostRate, int maxFrames);
    void render(float* l, float* r, int n, const Midi* midi, int nMidi);
    double latency() const { return convL_.latencyOut(); }   // the converter's, in host frames

    // The other threads: one at a time (each call takes the screen's lock).
    void tick(uint32_t ms);
    void button(int b, bool down);
    void key(int k, bool down);
    void knob(int k, int steps);
    struct Lights { uint32_t buttons = 0, keys = 0, dimKeys = 0; };
    Lights screen(std::vector<uint16_t>& rgb565);        // 240 x 240 into rgb565, and the lights

    using Objects = std::vector<std::vector<uint8_t>>;   // what the FM-1 keeps in flash; an empty one: none
    Objects save();
    void load(const Objects&);                            // restarts with them

private:
    struct FreeState { void operator()(void* p) const; };
    void powerOn(const Objects*, bool animate);
    void renderBlock();                                   // EVP_BLOCK more frames into the fifo
    void send(const Midi&);

    std::unique_ptr<void, FreeState> state_;
    std::mutex ui_;
    std::atomic<bool> audioBusy_{false};                  // held by render and by a restart
    RateConverter convL_, convR_;
    double step_ = 1.0;                                   // instrument frames per host frame
    std::vector<float> fifoL_, fifoR_;
    int fifo_ = 0;                                        // instrument frames waiting for the converter
};
