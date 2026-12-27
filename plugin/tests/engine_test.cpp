// SPDX-License-Identifier: GPL-3.0-only
// EviEngine without a host: silence without breath, tuning at every rate, MIDI timing, independent instances, saving,
// two threads, and what it costs.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

#include "EviEngine.h"
#include "evi_core.h"

static int fails;
static void check(bool ok, const char* what, double got = NAN) {
    std::printf("%s %s", ok ? "ok  " : "FAIL", what);
    if (!std::isnan(got)) std::printf(" (%.4g)", got);
    std::printf("\n");
    fails += !ok;
}
using Audio = std::vector<float>;
struct Msg { double t; uint8_t st, d1, d2; };

// `secs` of the left channel in blocks of `block`; the messages at their times, in seconds
static Audio run(EviEngine& e, double rate, double secs, int block, std::vector<Msg> msgs = {}) {
    Audio l(size_t(rate * secs) / size_t(block) * size_t(block)), r(l.size());
    size_t m = 0;
    for (size_t at = 0; at < l.size(); at += size_t(block)) {
        std::vector<EviEngine::Midi> midi;
        for (; m < msgs.size() && msgs[m].t * rate < double(at) + block; ++m)
            midi.push_back({std::max(0, int(msgs[m].t * rate) - int(at)), msgs[m].st, msgs[m].d1, msgs[m].d2});
        e.render(l.data() + at, r.data() + at, block, midi.data(), int(midi.size()));
    }
    return l;
}
static double rms(const Audio& a, size_t from, size_t to) {
    double s = 0;
    for (size_t i = from; i < to; ++i) s += double(a[i]) * a[i];
    return std::sqrt(s / double(to - from));
}
// a held tone's frequency, by the phase its strongest component advances between two halves
static double pitch(const Audio& a, double rate, double guess) {
    auto phase = [&](size_t from, size_t n) {
        double c = 0, s = 0;
        for (size_t i = 0; i < n; ++i) {
            const double w = 0.5 - 0.5 * std::cos(2 * M_PI * double(i) / double(n)), p = 2 * M_PI * guess * double(from + i) / rate;
            c += w * a[from + i] * std::cos(p);
            s += w * a[from + i] * std::sin(p);
        }
        return std::atan2(-s, c);
    };
    const size_t n = size_t(rate / 2);
    double d = phase(n + n / 4, n) - phase(n, n);
    while (d > M_PI) d -= 2 * M_PI;
    while (d < -M_PI) d += 2 * M_PI;
    return guess + d / (2 * M_PI) * rate / double(n / 4);
}

int main() {
    // (the first preset has a reverb: the checks allow for it)
    for (double rate : {44100.0, 48000.0, 96000.0}) {
        EviEngine e;
        e.prepare(rate, 128);
        auto quiet = run(e, rate, 0.5, 128, {{0.1, 0x90, 69, 100}, {0.1, 0xB0, 2, 0}});
        char what[80];
        std::snprintf(what, sizeof what, "%g Hz: a note with no breath is silent", rate);
        check(rms(quiet, quiet.size() / 2, quiet.size()) < 1e-4, what, rms(quiet, quiet.size() / 2, quiet.size()));
        auto tone = run(e, rate, 2.0, 128, {{0.0, 0xB0, 2, 100}});
        const double cents = 1200 * std::log2(pitch(tone, rate, 440.0) / 440.0);
        std::snprintf(what, sizeof what, "%g Hz: A4 in tune, cents off", rate);
        check(std::abs(cents) < 0.2, what, cents);
        check(rms(tone, tone.size() / 2, tone.size()) > 0.01, "breath sounds it", rms(tone, tone.size() / 2, tone.size()));
    }
    {   // the same whatever the host's block size
        EviEngine a, b;
        a.prepare(48000, 512);
        b.prepare(48000, 512);
        std::vector<Msg> m{{0.0, 0xB0, 2, 90}, {0.0, 0x90, 60, 100}};
        auto x = run(a, 48000, 0.96, 512, m), y = run(b, 48000, 0.96, 64, m);
        double d = 0;
        for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) d = std::max(d, double(std::abs(x[i] - y[i])));
        check(d < 1e-6, "blocks of 512 and of 64 give the same audio, difference", d);
    }
    {   // delay: from breath on a held note to the sound
        EviEngine e;
        e.prepare(48000, 64);
        run(e, 48000, 0.5, 64, {{0.0, 0xB0, 2, 0}, {0.0, 0x90, 81, 100}});
        auto x = run(e, 48000, 0.2, 64, {{0.0, 0xB0, 2, 127}});
        const double full = rms(x, x.size() / 2, x.size());
        size_t i = 0;
        while (i < x.size() && std::abs(x[i]) < 0.1 * full) ++i;
        check(i < 48 * 12, "full breath is heard within 12 ms (BR SLEW included), ms", double(i) / 48);
    }
    {   // instances keep to themselves
        EviEngine a, b, c;
        for (auto* e : {&a, &b, &c}) e->prepare(48000, 128);
        Audio alone = run(c, 48000, 0.5, 128, {{0.0, 0xB0, 2, 90}, {0.0, 0x90, 60, 100}});
        Audio al(128), ar(128), bl(128), br(128), got;
        EviEngine::Midi on[] = {{0, 0xB0, 2, 90}, {0, 0x90, 60, 100}};
        double other = 0;
        for (int i = 0; i < 187; ++i) {
            a.render(al.data(), ar.data(), 128, on, i ? 0 : 2);
            b.render(bl.data(), br.data(), 128, nullptr, 0);
            got.insert(got.end(), al.begin(), al.end());
            other = std::max(other, rms(bl, 0, 128));
        }
        check(std::equal(got.begin(), got.end(), alone.begin()), "an instance beside another sounds as alone");
        check(other < 1e-6, "and the other stays silent", other);
    }
    {   // the panel, saving, loading
        EviEngine a, b;
        std::vector<uint16_t> px, py;
        for (auto* e : {&a, &b}) for (int i = 0; i < 200; ++i) e->tick(16);     // (past the start-up screen)
        a.screen(px);
        a.knob(2, 1);                                     // PRESETS: P02
        a.knob(3, 5);                                     // BR. LEV. moved: an unsaved edit
        for (int i = 0; i < 100; ++i) a.tick(16);
        a.screen(py);
        check(px != py, "the panel changes the screen");
        b.load(a.save());
        for (int i = 0; i < 100; ++i) b.tick(16);
        b.screen(px);
        size_t diff = 0;
        for (size_t i = 0; i < 240u * 200u; ++i) diff += px[i] != py[i];
        check(diff == 0, "a saved state loads with the same preset and settings on the screen, pixels different", double(diff));
        a.prepare(48000, 128);
        b.prepare(48000, 128);
        std::vector<Msg> m{{0.0, 0xB0, 2, 90}, {0.0, 0x90, 60, 100}};
        auto x = run(a, 48000, 1, 128, m), y = run(b, 48000, 1, 128, m);
        check(std::abs(20 * std::log10(rms(x, 24000, 47000) / rms(y, 24000, 47000))) < 0.1, "and sounds the same");
    }
    {   // audio on one thread, the panel and restarts on another
        EviEngine e;
        e.prepare(48000, 128);
        std::atomic<bool> stop{false};
        float worst = 0;
        std::thread audio([&] {
            Audio l(128), r(128);
            EviEngine::Midi on[] = {{0, 0xB0, 2, 90}, {0, 0x90, 60, 100}};
            for (int i = 0; !stop; ++i) {
                e.render(l.data(), r.data(), 128, on, i % 200 ? 0 : 2);
                for (float x : l) worst = std::isfinite(x) ? std::max(worst, std::abs(x)) : 1e9f;
            }
        });
        std::vector<uint16_t> px;
        for (int i = 0; i < 3000; ++i) {
            e.tick(16);
            e.knob(i % 7, i % 3 - 1);
            e.button(i % 14, i & 1);
            e.screen(px);
            if (i % 500 == 499) e.load(e.save());
        }
        stop = true;
        audio.join();
        check(worst <= 1.2f, "two threads: the audio stays within bounds, peak", worst);
    }
    {
        EviEngine e;
        e.prepare(48000, 128);
        const auto t = std::chrono::steady_clock::now();
        run(e, 48000, 10, 128, {{0.0, 0xB0, 2, 90}, {0.0, 0x90, 60, 100}});
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
        std::printf("     one instance: %.1f %% of a core here\n", s * 10);
        const auto t2 = std::chrono::steady_clock::now();
        for (int i = 0; i < 300; ++i) e.tick(16);
        std::printf("     one screen frame: %.2f ms\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t2).count() * 1000 / 300);
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
