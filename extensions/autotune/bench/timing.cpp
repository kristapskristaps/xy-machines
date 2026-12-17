// Host comparison only. Reuse an identical two-second stereo phrase for each run.
#include "extension.cpp"
#include <chrono>
#include <cmath>
#include <cstdio>
using namespace opxy;
using namespace opxy::extensions::autotune;
int main() {
    static i32 phrase[1400][2 * block_frames];
    double phase = 0;
    for (u32 b = 0; b < 1400; ++b) {
        for (u32 i = 0; i < block_frames; ++i) {
            double t = (b * block_frames + i) / 44100.;
            phase += 6.283185307 * (180 + 45 * std::sin(7*t) + 3*std::sin(35*t)) / 44100.;
            i32 sample = static_cast<i32>((std::sin(phase) + 0.3*std::sin(2*phase)) * 1000000);
            phrase[b][2*i] = sample;
            phrase[b][2*i+1] = sample / 2;
        }
    }
    for (unsigned mode = 0; mode < 4; ++mode) {
        reset_input();
        prepare_input(3, mode >= 2, mode == 1 ? 10 : 15, 0,
                      mode == 3 ? VocalChoices{{7, 5, 1, 1}} : VocalChoices{});
        unsigned sum = 0;
        auto start = std::chrono::steady_clock::now();
        for (int pass = 0; pass < 60; ++pass) {
            for (auto& block : phrase) {
                i32 out[2*block_frames];
                for (u32 j = 0; j < 2*block_frames; ++j) out[j] = block[j];
                process_input(out);
                sum += static_cast<u32>(out[0]);
            }
        }
        auto elapsed = std::chrono::steady_clock::now() - start;
        std::printf("%.2f %u\n", std::chrono::duration<double,std::nano>(elapsed).count()/84000, sum);
    }
}
