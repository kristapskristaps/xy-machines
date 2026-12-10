#include "core.h"
#include <opxy/q31.hpp>

namespace afterlight {
namespace {
using opxy::i32;
using opxy::u32;
using opxy::q31::add;
using opxy::q31::multiply;

constexpr unsigned wet_frames = opxy::block_frames / 4;
constexpr i32 unity = opxy::q31::maximum;
constexpr i32 diffusion = 1181116006; // 0.55
constexpr unsigned ages[4] = {389, 503, 669, 833};
constexpr u32 phase_steps[4] = {21429, 30192, 17531, 37983};

// Loop gains for a -60 dB decay, 0.8 to 24 seconds at minimum Size, evenly spaced in log time.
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

template <unsigned shift>
i32 glide(i32 current, i32 target) {
    const i32 difference = target - current;
    const i32 step = difference / (1 << shift);
    return current + (step ? step : (difference > 0) - (difference < 0));
}

// A unity-gain half-band FIR with two zero taps. Two stages remove the
// upper bands before the tank runs at 11.025 kHz. Keep delay times in ms.
template <unsigned frames, unsigned input_shift>
void decimate(const i32* input, i32 (&history)[6], i32* output) {
    i32 samples[frames + 6];
    for (unsigned i = 0; i < 6; ++i) samples[i] = history[i];
    for (unsigned i = 0; i < frames; ++i) samples[i + 6] = input[i] >> input_shift;
    for (unsigned i = 0; i < frames; i += 2) {
        const i32 inner = (samples[i + 2] >> 5) + (samples[i + 4] >> 5);
        const i32 outer = (samples[i] >> 5) + (samples[i + 6] >> 5);
        output[i / 2] = (samples[i + 3] >> 1) + 9 * inner - outer;
    }
    for (unsigned i = 0; i < 6; ++i) history[i] = samples[frames + i];
}

template <unsigned frames, unsigned stride>
i32 read(const i32* line, u32 position, u32 written, u32 age) {
    return age <= written ? line[((position - age) & (frames - 1)) * stride] : 0;
}

template <unsigned frames, unsigned stride>
i32 fractional(const i32* line, u32 position, u32 written, i32 delay) {
    const u32 age = static_cast<u32>(delay) >> 12;
    const i32 fraction = delay & 4095;
    const i32 near = read<frames, stride>(line, position, written, age);
    if (!fraction) return near;
    const i32 far = read<frames, stride>(line, position, written, age + 1);
    const i32 delta = (far >> 1) - (near >> 1);
    return add(near, 2 * multiply(delta, fraction << 19));
}

i32 allpass(i32* line, u32 position, u32 written, unsigned age, i32 input) {
    const i32 delayed = read<diffuser_frames, 2>(line, position, written, age);
    const i32 output = add(delayed, -multiply(input, diffusion));
    line[(position & (diffuser_frames - 1)) * 2] = add(input, multiply(output, diffusion));
    return output;
}

i32 diffuse(i32* lines, u32 position, u32 written, i32 input, u32 a, u32 b, u32 c) {
    input = allpass(lines, position, written, a, input);
    input = allpass(lines + 2 * diffuser_frames, position, written, b, input);
    return allpass(lines + 4 * diffuser_frames, position, written, c, input);
}

i32 bloom_return(i32* line, u32 position, u32 written, i32 early, i32 bloom,
                 unsigned a, unsigned b, unsigned c) {
    line[(position & (return_frames - 1)) * 2] = early;
    const i32 late = (read<return_frames, 2>(line, position, written, a) >> 3)
                   + (read<return_frames, 2>(line, position, written, b) >> 2)
                   + (read<return_frames, 2>(line, position, written, c) >> 1);
    return add(multiply(early, unity - bloom), multiply(late, bloom));
}

i32 predelay(i32* line, u32 position, u32 written, i32 input, i32 time) {
    line[(position & (return_frames - 1)) * 2] = input;
    return time ? fractional<return_frames, 2>(line, position, written, time) : input;
}

void expand(const i32* wet, i32& previous, opxy::Channel output) {
    for (unsigned i = 0; i < wet_frames; ++i) {
        const i32 next = opxy::q31::shift_left(wet[i], 2);
        const i32 quarter = (next >> 2) - (previous >> 2);
        output[i * 4] = previous;
        output[i * 4 + 1] = previous + quarter;
        output[i * 4 + 2] = previous + quarter * 2;
        output[i * 4 + 3] = next - quarter;
        previous = next;
    }
}

i32 delay_target(State& state, unsigned line) {
    const u32 phase = state.phase[line] >> 16;
    const i32 triangle = static_cast<i32>(phase < 32768 ? phase : 65535 - phase) - 16384;
    state.phase[line] += phase_steps[line] * opxy::block_frames;
    // At full Size, the tank takes 2.25x as long to circulate. At full
    // Drift, the taps travel +/- four wet samples at independent rates.
    return static_cast<i32>(ages[line]) * (4096 + state.size) + triangle * state.drift / 16384;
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
    const i32 loss = unity - (386547057 + multiply(control(parameters[1]), 1503238554));
    const i32 loss_squared = multiply(loss, loss);
    const i32 tone_target = unity - multiply(loss_squared, loss_squared);
    const i32 drift_target = control(parameters[2]) >> 17;
    const i32 bloom_target = control(parameters[3]);
    const i32 size_target = multiply(control(parameters[4]), 5120);
    const i32 predelay_target = multiply(control(parameters[5]), 1874 * 4096);
    const i32 width_target = (unity >> 1) + (control(parameters[6]) >> 1);
    // Bass clockwise retains more low end in the signal driving the tank.
    const i32 bass_target = 109704480 - multiply(control(parameters[7]), 73269215);

    i32 delay_end[4], delay_step[4];
    for (unsigned line = 0; line < 4; ++line) {
        const i32 target = decay[row][line] + multiply(decay[row + 1][line] - decay[row][line], fraction);
        state.feedback[line] = state.started ? glide<4>(state.feedback[line], target) : target;
    }
    state.tone = state.started ? glide<4>(state.tone, tone_target) : tone_target;
    state.bass_alpha = state.started ? glide<4>(state.bass_alpha, bass_target) : bass_target;
    state.size = state.started ? glide<5>(state.size, size_target) : size_target;
    state.drift = state.started ? glide<5>(state.drift, drift_target) : drift_target;
    if (!state.started) {
        state.bloom = bloom_target;
        state.width = width_target;
        state.predelay = predelay_target;
    }
    for (unsigned line = 0; line < 4; ++line) {
        delay_end[line] = delay_target(state, line);
        if (!state.started) state.delay[line] = delay_end[line];
        delay_step[line] = (delay_end[line] - state.delay[line]) / static_cast<i32>(wet_frames);
    }
    state.started = true;

    const i32 bloom_end = glide<5>(state.bloom, bloom_target);
    const i32 width_end = glide<5>(state.width, width_target);
    const i32 pre_end = glide<5>(state.predelay, predelay_target);
    const i32 bloom_step = (bloom_end - state.bloom) / static_cast<i32>(wet_frames);
    const i32 width_step = (width_end - state.width) / static_cast<i32>(wet_frames);
    const i32 pre_step = (pre_end - state.predelay) / static_cast<i32>(wet_frames);
    i32 half[opxy::block_frames / 2], wet_l[wet_frames], wet_r[wet_frames];
    decimate<opxy::block_frames, 3>(left, state.decimator_history[0][0], half);
    decimate<opxy::block_frames / 2, 0>(half, state.decimator_history[0][1], wet_l);
    decimate<opxy::block_frames, 3>(right, state.decimator_history[1][0], half);
    decimate<opxy::block_frames / 2, 0>(half, state.decimator_history[1][1], wet_r);

    i32* const tank = buffer.words;
    i32* const diffusers = tank + 4 * tank_frames;
    i32* const predelays = diffusers + 6 * diffuser_frames;
    i32* const returns = predelays + 2 * return_frames;
    u32 position = state.position;
    u32 written = state.written;
    for (unsigned i = 0; i < wet_frames; ++i) {
        const i32 in_l = predelay(predelays, position, written, wet_l[i], state.predelay);
        const i32 in_r = predelay(predelays + 1, position, written, wet_r[i], state.predelay);
        state.bass[0] += multiply(in_l - state.bass[0], state.bass_alpha);
        state.bass[1] += multiply(in_r - state.bass[1], state.bass_alpha);
        const i32 l = diffuse(diffusers, position, written, in_l - state.bass[0], 47, 103, 199);
        const i32 r = diffuse(diffusers + 1, position, written, in_r - state.bass[1], 67, 143, 239);

        i32 tap[4];
        i32 filtered[4];
        for (unsigned line = 0; line < 4; ++line) {
            tap[line] = fractional<tank_frames, 4>(tank + line, position, written, state.delay[line]);
            state.delay[line] += delay_step[line];
            const i32 delta = (tap[line] >> 1) - (state.damper[line] >> 1);
            state.damper[line] = add(state.damper[line], 2 * multiply(delta, state.tone));
            filtered[line] = multiply(state.damper[line], state.feedback[line]) >> 1;
        }

        // Orthogonal Hadamard feedback (each entry +/- 1/2). Store all
        // four current writes together to improve spatial locality.
        const i32 sum_a = add(filtered[0], filtered[1]);
        const i32 diff_a = filtered[0] - filtered[1];
        const i32 sum_b = add(filtered[2], filtered[3]);
        const i32 diff_b = filtered[2] - filtered[3];
        i32* const write = tank + 4 * (position & (tank_frames - 1));
        write[0] = add(add(sum_a, sum_b), l >> 1);
        write[1] = add(add(diff_a, diff_b), r >> 1);
        write[2] = add(add(sum_a, -sum_b), -(l >> 1));
        write[3] = add(add(diff_a, -diff_b), -(r >> 1));

        const i32 mid = add((tap[0] >> 1) - (tap[3] >> 1), (tap[1] >> 1) - (tap[2] >> 1));
        const i32 side = add((tap[0] >> 1) - (tap[1] >> 1), (tap[2] >> 1) - (tap[3] >> 1));
        const i32 spread = multiply(side, state.width);
        wet_l[i] = bloom_return(returns, position, written, add(mid, spread), state.bloom, 535, 1087, 1753);
        wet_r[i] = bloom_return(returns + 1, position, written, add(mid, -spread), state.bloom, 631, 1159, 1853);
        state.bloom += bloom_step;
        state.width += width_step;
        state.predelay += pre_step;
        ++position;
        if (written < return_frames) ++written;
    }

    for (unsigned line = 0; line < 4; ++line) state.delay[line] = delay_end[line];
    state.bloom = bloom_end;
    state.width = width_end;
    state.predelay = pre_end;
    state.position = position;
    state.written = written;
    expand(wet_l, state.previous_wet[0], left);
    expand(wet_r, state.previous_wet[1], right);
}
}
