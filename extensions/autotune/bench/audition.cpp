// Render equal-length takes of one synthetic vowel through the DSP.
// Output is signed 16-bit mono at 44100 Hz on the host.
#include "extension.cpp"
#include <cmath>
#include <cstdio>

using namespace opxy;
using namespace opxy::extensions::autotune;

static double resonance(double hz, double center, double width) {
    const double x = (hz - center) / width;
    return 1 / (1 + x*x);
}

int main(int argc, char**) {
    constexpr double rate = 44100, tau = 6.283185307179586;
    constexpr u32 frames = 4 * 44100;
    const double notes[] = {0.35, 3.32, 4.65, 7.39, 4.73, 2.64, -0.29};
    const double starts[] = {0, 0.62, 1.03, 1.44, 2.08, 2.45, 2.89};
    static i32 phrase[frames];
    double phase = 0;
    u32 note = 0;
    for (u32 i = 0; i < frames; ++i) {
        const double t = i / rate;
        if (note < 6 && t >= starts[note+1]) ++note;
        const double age = t - starts[note];
        const double glide = note ? (notes[note-1] - notes[note]) * std::exp(-age/0.048) : -1.3*std::exp(-age/0.085);
        const double f = 220 * std::exp2((notes[note] + glide + 0.24*std::sin(tau*5.2*t))/12);
        phase += tau*f/rate;
        double vowel = 0;
        for (u32 h = 1; h <= 24; ++h) {
            const double level = 1 + 3*resonance(f*h, 660, 110) +
                2*resonance(f*h, 1160, 120) + resonance(f*h, 2550, 170);
            vowel += level * std::sin(phase*h) / (h*std::sqrt(double(h)));
        }
        const double fade = std::fmin(1.,std::fmin(40*t, std::fmax(0.,(3.77-t)*6)));
        phrase[i] = static_cast<i32>(1000000 * vowel * fade * (1 - 0.3*std::exp(-age/0.04)));
    }
    const bool stacks = argc > 1;
    const u32 modes[] = {0, 1, 1, 27, 28, 29};
    for (u32 take = 0; take < (stacks ? 6u : 4u); ++take) {
        reset_input();
        if (stacks) prepare_input(modes[take], 1, 15, 0xab5, {{take == 1 ? 8u : take == 2 ? 9u : 0u, 6, 0, 0}});
        else prepare_input(take ? 24 : 0, take >= 2, take == 1 ? 10 : 15, 0,
                      {{take == 2 ? 3u : take == 3 ? 5u : 0u, take == 2 ? 2u : 4u, 0, 0}});
        for (u32 i = 0; i < frames; i += block_frames) {
            i32 stereo[2*block_frames] = {};
            for (u32 j = 0; j < block_frames && i+j < frames; ++j)
                stereo[2*j] = stereo[2*j+1] = phrase[i+j];
            process_input(stereo);
            for (u32 j = 0; j < block_frames && i+j < frames; ++j) {
                const i32 sample = stereo[2*j] / 160;
                if (sample < -32768 || sample > 32767) return 1;
                const i16 pcm = static_cast<i16>(sample);
                if (std::fwrite(&pcm, sizeof(pcm), 1, stdout) != 1) return 2;
            }
        }
    }
}
