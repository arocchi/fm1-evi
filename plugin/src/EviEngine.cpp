// SPDX-License-Identifier: GPL-3.0-only
#include "EviEngine.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>

#include "evi_core.h"

namespace {
constexpr int kBlock = int(EVP_BLOCK);

void* allocState() {
    const auto bytes = size_t(evp_state_size());          // (a multiple of 16)
#ifdef _WIN32
    void* p = _aligned_malloc(bytes, 64);
#else
    void* p = nullptr;
    if (posix_memalign(&p, 64, bytes) != 0) p = nullptr;
#endif
    if (!p) throw std::bad_alloc();
    return p;
}

struct Hold {                                             // waits for the audio block in progress
    explicit Hold(std::atomic<bool>& f) : f_(f) { while (f_.exchange(true, std::memory_order_acquire)) std::this_thread::yield(); }
    ~Hold() { f_.store(false, std::memory_order_release); }
    std::atomic<bool>& f_;
};
}

void EviEngine::FreeState::operator()(void* p) const {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}

EviEngine::EviEngine() : state_(allocState()) {
    powerOn(nullptr, true);
    prepare(48000.0, 512);
}

void EviEngine::powerOn(const Objects* objects, bool animate) {
    if (!evp_state_init(state_.get())) std::abort();      // the build is wrong: a field is not where it must be
    evp_bind(state_.get());
    if (objects)
        for (size_t i = 0; i < objects->size() && i < evp_nobjects(); ++i)
            if (!(*objects)[i].empty()) evp_object_put(uint32_t(i), (*objects)[i].data(), int((*objects)[i].size()));
    evp_boot(animate);
}

void EviEngine::prepare(double hostRate, int maxFrames) {
    Hold h(audioBusy_);
    convL_.prepare(EVP_RATE, hostRate, maxFrames);
    convR_.prepare(EVP_RATE, hostRate, maxFrames);
    step_ = EVP_RATE / hostRate;
    fifoL_.assign(size_t(convL_.maxInputFor(maxFrames) + 2 * RateConverter::kHalf + 2 * kBlock), 0.0f);
    fifoR_ = fifoL_;
    fifo_ = 0;
}

void EviEngine::send(const Midi& m) {
    if (m.st >= 0x80 && m.st < 0xF0) evp_midi(m.st, m.d1, m.d2);
}

void EviEngine::renderBlock() {
    int32_t b[2 * EVP_BLOCK];
    evp_render(b);
    for (int i = 0; i < kBlock; ++i) {
        fifoL_[size_t(fifo_ + i)] = float(b[2 * i]) * (1.0f / 8388608.0f);
        fifoR_[size_t(fifo_ + i)] = float(b[2 * i + 1]) * (1.0f / 8388608.0f);
    }
    fifo_ += kBlock;
}

void EviEngine::render(float* l, float* r, int n, const Midi* midi, int nMidi) {
    if (n <= 0) return;
    if (audioBusy_.exchange(true, std::memory_order_acquire)) {   // restarting: a moment of silence
        std::fill(l, l + n, 0.0f);
        std::fill(r, r + n, 0.0f);
        return;
    }
    evp_bind(state_.get());
    const int need = convL_.inputNeeded(n);
    if (size_t(need + kBlock) > fifoL_.size()) {          // a larger block than the host announced
        fifoL_.resize(size_t(need + kBlock), 0.0f);
        fifoR_.resize(fifoL_.size(), 0.0f);
    }
    // each message goes in before the control block that starts nearest to it
    int at = 0;
    while (fifo_ < need) {
        while (at < nMidi && midi[at].at * step_ < fifo_ + kBlock / 2) send(midi[at++]);
        renderBlock();
    }
    while (at < nMidi) send(midi[at++]);
    convL_.process(fifoL_.data(), need, l, n);
    convR_.process(fifoR_.data(), need, r, n);
    fifo_ -= need;
    std::memmove(fifoL_.data(), fifoL_.data() + need, size_t(fifo_) * sizeof(float));
    std::memmove(fifoR_.data(), fifoR_.data() + need, size_t(fifo_) * sizeof(float));
    audioBusy_.store(false, std::memory_order_release);
}

void EviEngine::tick(uint32_t ms) {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    evp_tick(ms);
}
void EviEngine::button(int b, bool down) {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    evp_button(uint32_t(b), down);
}
void EviEngine::key(int k, bool down) {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    evp_key(uint32_t(k), down);
}
void EviEngine::knob(int k, int steps) {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    evp_knob(uint32_t(k), steps);
}
EviEngine::Lights EviEngine::screen(std::vector<uint16_t>& px) {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    px.resize(240 * 240);
    const uint16_t* s = evp_screen();
    for (size_t i = 0; i < px.size(); ++i) px[i] = uint16_t(s[i] >> 8 | s[i] << 8);
    Lights l;
    evp_lights(&l.buttons, &l.keys, &l.dimKeys);
    return l;
}

EviEngine::Objects EviEngine::save() {
    std::lock_guard<std::mutex> g(ui_);
    evp_bind(state_.get());
    evp_flush();
    Objects out(evp_nobjects());
    std::vector<uint8_t> b(evp_object_max());
    for (size_t i = 0; i < out.size(); ++i) {
        const int n = evp_object_get(uint32_t(i), b.data());
        if (n > 0) out[i].assign(b.begin(), b.begin() + n);
    }
    return out;
}
void EviEngine::load(const Objects& objects) {
    std::lock_guard<std::mutex> g(ui_);
    Hold h(audioBusy_);
    powerOn(&objects, false);
}
