#include "../fx.cpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr unsigned block_frames = opxy::block_frames;
constexpr double q31 = 2147483648.0;
using opxy::i32;

struct Response {
    double early = 0;
    double late = 0;
    double stereo_difference = 0;
    double peak = 0;
    unsigned onset = 0;
};

Response impulse(i32 decay, i32 bloom, i32 size = 0, i32 predelay = 0, i32 width = 0) {
    static i32 scratch[afterlight::buffer_words];
    std::fill_n(scratch, afterlight::buffer_words, 0x72612419);
    afterlight::State state;
    afterlight::initialize(state);
    i32 parameters[8] = {decay, 0x58000000, 0x48000000, bloom, size, predelay, width};
    Response response;
    for (unsigned frame = 0; frame < 44100 * 6; frame += block_frames) {
        i32 left[block_frames] = {}, right[block_frames] = {};
        if (frame == 0) left[0] = 0x40000000;
        afterlight::process(state, {scratch, afterlight::buffer_words}, left, right, parameters);
        for (unsigned i = 0; i < block_frames; ++i) {
            const unsigned sample = frame + i;
            const double l = left[i] / q31, r = right[i] / q31;
            if (!response.onset && (left[i] || right[i])) response.onset = sample;
            const double energy = l * l + r * r;
            if (sample < 44100) response.early += energy;
            if (sample > 44100 * 3) response.late += energy;
            response.stereo_difference += (l - r) * (l - r);
            response.peak = std::max(response.peak, std::max(std::abs(l), std::abs(r)));
        }
    }
    return response;
}
}

int main() {
    const Response short_decay = impulse(0, 0);
    const Response long_decay = impulse(0x7fffffff, 0);
    const Response bloom = impulse(0x7fffffff, 0x7fffffff);
    if (short_decay.onset < 1400 || short_decay.onset > 1600 ||
        bloom.onset < 3600 || bloom.onset > 3900 || short_decay.peak < .005 ||
        short_decay.stereo_difference < short_decay.early * .1 ||
        long_decay.late < .00001 || short_decay.late > long_decay.late * .001) {
        std::puts("FAIL Afterlight impulse onset, stereo width, or decay separation");
        return 1;
    }

    const Response large = impulse(0x7fffffff, 0, 0x7fffffff);
    const Response delayed = impulse(0x7fffffff, 0, 0, 0x7fffffff);
    const Response wide = impulse(0x7fffffff, 0, 0, 0, 0x7fffffff);
    if (large.onset < 3400 || large.onset > 3600 || large.late < long_decay.late * 1.5 ||
        delayed.onset < 8900 || delayed.onset > 9200 ||
        wide.stereo_difference < long_decay.stereo_difference * 3) {
        std::puts("FAIL Afterlight Size, Predelay, or Width response");
        return 1;
    }

    static i32 scratch[afterlight::buffer_words];
    afterlight::State state;
    afterlight::initialize(state);
    i32 parameters[8] = {0x7fffffff, 0, 0x7fffffff, 0};
    for (unsigned block = 0; block < 1600; ++block) {
        // Full-scale alternating, common-mode and opposed-polarity inputs.
        i32 left[block_frames], right[block_frames];
        for (unsigned i = 0; i < block_frames; ++i) {
            left[i] = (i & 1) ? 0x7fffffff : -0x7fffffff - 1;
            right[i] = (block & 1) ? left[i] : ~left[i];
        }
        parameters[1] = parameters[3] = (block & 16) ? 0x7fffffff : 0;
        parameters[4] = parameters[5] = parameters[6] = parameters[7] = (block & 32) ? 0x7fffffff : 0;
        afterlight::process(state, {scratch, afterlight::buffer_words}, left, right, parameters);
    }
    afterlight::initialize(state);
    for (unsigned block = 0; block < 150; ++block) {
        i32 left[block_frames] = {}, right[block_frames] = {};
        afterlight::process(state, {scratch, afterlight::buffer_words}, left, right, parameters);
        for (unsigned i = 0; i < block_frames; ++i) {
            if (left[i] || right[i]) {
                std::puts("FAIL Afterlight read audio from before reset");
                return 1;
            }
        }
    }

    i32 left[block_frames] = {1}, right[block_frames] = {-1};
    afterlight::process(state, {scratch, afterlight::buffer_words - 1}, left, right, parameters);
    if (left[0] || right[0]) {
        std::puts("FAIL Afterlight accepted an undersized buffer");
        return 1;
    }
    return 0;
}
