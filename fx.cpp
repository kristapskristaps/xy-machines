#include "core.h"
#include <opxy/q31.hpp>

namespace afterlight {
namespace {
using opxy::i32;
using opxy::u32;
using opxy::q31::add;
using opxy::q31::multiply;

constexpr u32 tank_size = 4096;
constexpr u32 diffuser_size = 1024;
constexpr u32 bloom_size = 8192;
constexpr u32 channel_words = 3 * diffuser_size + bloom_size;
constexpr i32 diffusion = 1181116006; // 0.55
constexpr i32 bass_alpha = 27917287; // About 92 Hz at 44.1 kHz.
constexpr unsigned ages[4] = {1549, 2017, 2677, 3329};
constexpr u32 phase_steps[4] = {21429, 30192, 17531, 37983};

// Loop gains for a -60 dB decay, 0.8 to 24 seconds, evenly spaced in log time.
// Each column compensates for its own delay length.
constexpr i32 decay[17][4] = {
    {1585667696, 1446825852, 1271433971, 1119055521},
    {1680490806, 1560490569, 1405679007, 1267830425},
    {1761285296, 1658884824, 1524511006, 1402457046},
    {1829438885, 1742954364, 1627892262, 1521685215},
    {1886464380, 1814029438, 1716579562, 1625452248},
    {1933866457, 1873607104, 1791803503, 1714499038},
    {1973060434, 1923203177, 1855025387, 1790047482},
    {2005328747, 1964259790, 1907767479, 1853555413},
    {2031803088, 1998093968, 1951503787, 1906545121},
    {2053462898, 2025874498, 1987596557, 1950492792},
    {2071143545, 2048617181, 2017265004, 1986764009},
    {2085549579, 2067191157, 2041575395, 2016581814},
    {2097270079, 2082331259, 2061444363, 2041016362},
    {2106794239, 2094653059, 2077649701, 2060987974},
    {2114526132, 2104668516, 2090844802, 2077277802},
    {2120798106, 2112801010, 2101574280, 2090542207},
    {2125882594, 2119399099, 2110289301, 2101328373},
};

i32 control(i32 value) { return value < 0 ? 0 : value; }

i32 slew(i32 value, i32 target, i32 divisor) {
    const i32 difference = target - value;
    const i32 step = difference / divisor;
    return value + (step ? step : (difference > 0) - (difference < 0));
}

template <u32 size>
i32 read(const i32* line, const State& state, u32 age) {
    return age <= state.written ? line[(state.position - age) & (size - 1)] : 0;
}

i32 allpass(i32* line, const State& state, u32 age, i32 input) {
    const i32 delayed = read<diffuser_size>(line, state, age);
    const i32 output = add(delayed, -multiply(input, diffusion));
    line[state.position & (diffuser_size - 1)] = add(input, multiply(output, diffusion));
    return output;
}

i32 diffuse(i32* lines, const State& state, i32 input, u32 a, u32 b, u32 c) {
    input = allpass(lines, state, a, input);
    input = allpass(lines + diffuser_size, state, b, input);
    return allpass(lines + 2 * diffuser_size, state, c, input);
}

i32 tank_tap(const i32* line, const State& state, u32 delay) {
    const u32 age = delay >> 12;
    const i32 near = read<tank_size>(line, state, age);
    const i32 far = read<tank_size>(line, state, age + 1);
    // The difference between half-scale taps fits in a signed word.
    const i32 delta = (far >> 1) - (near >> 1);
    return add(near, 2 * multiply(delta, static_cast<i32>((delay & 4095) << 19)));
}

i32 delayed_return(i32* line, const State& state, i32 early, u32 a, u32 b, u32 c) {
    line[state.position & (bloom_size - 1)] = early;
    const i32 late = (read<bloom_size>(line, state, a) >> 3)
                   + (read<bloom_size>(line, state, b) >> 2)
                   + (read<bloom_size>(line, state, c) >> 1);
    return add(multiply(early, opxy::q31::maximum - state.bloom), multiply(late, state.bloom));
}
}

void initialize(State& state) {
    state = State{};
    state.phase[1] = 0x53000000u;
    state.phase[2] = 0x92000000u;
    state.phase[3] = 0xde000000u;
}

void process(State& state, opxy::Buffer buffer, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters) {
    if (!buffer.words || buffer.count < buffer_words) {
        for (unsigned i = 0; i < opxy::block_frames; ++i) left[i] = right[i] = 0;
        return;
    }

    const u32 decay_word = static_cast<u32>(control(parameters[0]));
    const unsigned row = decay_word >> 27;
    const i32 fraction = static_cast<i32>((decay_word & 0x07ffffffu) << 4);
    const i32 tone_target = 386547057 + multiply(control(parameters[1]), 1503238554);
    const i32 drift_target = control(parameters[2]) >> 16;
    const i32 bloom_target = control(parameters[3]);
    for (unsigned line = 0; line < 4; ++line) {
        const i32 target = decay[row][line] + multiply(decay[row + 1][line] - decay[row][line], fraction);
        state.feedback[line] = state.started ? slew(state.feedback[line], target, 16) : target;
    }
    state.tone = state.started ? slew(state.tone, tone_target, 16) : tone_target;
    if (!state.started) {
        state.drift = drift_target * 1024;
        state.bloom = bloom_target;
        state.started = true;
    }

    i32* const tank = buffer.words;
    i32* const diffuse_l = tank + 4 * tank_size;
    i32* const diffuse_r = diffuse_l + channel_words;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        state.bloom = slew(state.bloom, bloom_target, 2048);
        state.drift = slew(state.drift, drift_target * 1024, 2048);

        const i32 in_l = left[i] >> 3;
        const i32 in_r = right[i] >> 3;
        state.bass[0] += multiply(in_l - state.bass[0], bass_alpha);
        state.bass[1] += multiply(in_r - state.bass[1], bass_alpha);
        const i32 l = diffuse(diffuse_l, state, in_l - state.bass[0], 193, 421, 809);
        const i32 r = diffuse(diffuse_r, state, in_r - state.bass[1], 263, 571, 947);

        i32 tap[4];
        i32 filtered[4];
        for (unsigned line = 0; line < 4; ++line) {
            const u32 phase = state.phase[line] >> 16;
            const i32 triangle = static_cast<i32>(phase < 32768 ? phase : 65535 - phase) - 16384;
            // Independent, slow delay modulation with a depth of up to 16 samples.
            const i32 offset = triangle * (state.drift >> 19) / 16;
            const u32 delay = static_cast<u32>(static_cast<i32>(ages[line] << 12) + offset);
            state.phase[line] += phase_steps[line];
            tap[line] = tank_tap(tank + tank_size * line, state, delay);
            const i32 half_delta = (tap[line] >> 1) - (state.damper[line] >> 1);
            state.damper[line] = add(state.damper[line], 2 * multiply(half_delta, state.tone));
            filtered[line] = multiply(state.damper[line], state.feedback[line]) >> 1;
        }

        // Orthogonal Hadamard feedback (each entry +/- 1/2), with stereo
        // injection and output projections on independent tank directions.
        const i32 sum_a = add(filtered[0], filtered[1]);
        const i32 diff_a = filtered[0] - filtered[1];
        const i32 sum_b = add(filtered[2], filtered[3]);
        const i32 diff_b = filtered[2] - filtered[3];
        const u32 position = state.position & (tank_size - 1);
        tank[position] = add(add(sum_a, sum_b), l >> 1);
        tank[tank_size + position] = add(add(diff_a, diff_b), r >> 1);
        tank[2 * tank_size + position] = add(add(sum_a, -sum_b), -(l >> 1));
        tank[3 * tank_size + position] = add(add(diff_a, -diff_b), -(r >> 1));

        const i32 mid = add((tap[0] >> 1) - (tap[3] >> 1), (tap[1] >> 1) - (tap[2] >> 1));
        const i32 side = add((tap[0] >> 1) - (tap[1] >> 1), (tap[2] >> 1) - (tap[3] >> 1));
        const i32 early_l = add(mid, side >> 1);
        const i32 early_r = add(mid, -(side >> 1));
        left[i] = opxy::q31::shift_left(delayed_return(diffuse_l + 3 * diffuser_size, state,
                                                      early_l, 2143, 4337, 7013), 2);
        right[i] = opxy::q31::shift_left(delayed_return(diffuse_r + 3 * diffuser_size, state,
                                                       early_r, 2503, 4637, 7411), 2);
        ++state.position;
        if (state.written < bloom_size) ++state.written;
    }
}
}
