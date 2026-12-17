#include "extension.cpp"
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <cstring>

namespace {
using namespace opxy;
using namespace opxy::extensions::autotune;
constexpr double tau = 6.283185307179586, sample_rate = 44100.0;
constexpr double peak = 2147483648.0;
constexpr u32 delay = 672;

bool expect(bool condition, const char* name) {
    if (!condition) std::fprintf(stderr, "Failed: %s\n", name);
    return condition;
}

i32 tone(double frequency, u32 frame) {
    const double p = tau * frequency * frame / sample_rate;
    return static_cast<i32>(peak * (0.34 * std::sin(p) + 0.13 * std::sin(2 * p) + 0.06 * std::sin(3 * p)));
}

bool tunes(double input, double target, bool opposite, u32 scale = 2, u32 retune = 0,
           u32 amount = 15, u32 mask = 0, i32 attenuation = 1) {
    reset_input();
    prepare_input(scale, retune, amount, mask);
    i32 stereo[2 * block_frames];
    double first = -1, last = 0;
    u32 crossings = 0;
    i32 previous = 0;
    i32 highest = 0;
    bool stereo_ok = true;
    for (u32 start = 0; start < 768 * block_frames; start += block_frames) {
        for (u32 i = 0; i < block_frames; ++i) {
            const i32 value = tone(input, start + i) / attenuation;
            stereo[2 * i] = opposite ? -value : 0;
            stereo[2 * i + 1] = value;
        }
        process_input(stereo);
        for (u32 i = 0; i < block_frames; ++i) {
            const i32 right = stereo[2 * i + 1];
            const i32 left = stereo[2 * i];
            stereo_ok &= opposite ? std::abs(left + right) < 16 : left == 0;
            if (start >= 16384 && previous <= 0 && right > 0) {
                const double time = start + i - 1 + double(-previous) / (right - previous);
                if (first < 0) first = time;
                last = time;
                ++crossings;
            }
            if (start >= 16384 && right > highest) highest = right;
            previous = right;
        }
    }
    const double detected = crossings > 1 ? (crossings - 1) * sample_rate / (last - first) : 0;
    const double cents = 1200.0 * std::log2(detected / target);
    if (std::abs(cents) > 5.0)
        std::fprintf(stderr, "%.1f Hz input: %.3f Hz output, expected %.3f Hz (%.2f cents)\n",
                     input, detected, target, cents);
    return expect(stereo_ok, "stereo balance and polarity") &&
        expect(highest > peak * 0.32 / attenuation, "voiced output keeps its level") &&
        expect(std::abs(cents) <= 5.0, "nearest permitted pitch");
}

double vibrato_error(u32 mode, u32 retune, u32 amount = 15) {
    constexpr double c3 = 130.81278265;
    reset_input();
    prepare_input(mode, retune, amount, 0);
    i32 stereo[2 * block_frames];
    double phase = 0, last_crossing = 0, error = 0;
    i32 previous = 0;
    u32 count = 0;
    for (u32 start = 0; start < 1536 * block_frames; start += block_frames) {
        for (u32 i = 0; i < block_frames; ++i) {
            const double time = (start + i) / sample_rate;
            const double cents = 45.0 + 45.0 * std::sin(tau * 5.4 * time);
            phase += tau * c3 * std::exp2(cents / 1200.0) / sample_rate;
            const double vowel = 0.34 * std::sin(phase) + 0.13 * std::sin(2 * phase) +
                0.06 * std::sin(3 * phase);
            stereo[2 * i] = stereo[2 * i + 1] = static_cast<i32>(peak * vowel);
        }
        process_input(stereo);
        for (u32 i = 0; i < block_frames; ++i) {
            const i32 current = stereo[2 * i];
            if (start >= 8192 && previous <= 0 && current > 0) {
                const double crossing = start + i - 1.0 - double(previous) / (current - previous);
                if (last_crossing) {
                    const double frequency = sample_rate / (crossing - last_crossing);
                    error += std::abs(1200.0 * std::log2(frequency / c3));
                    ++count;
                }
                last_crossing = crossing;
            }
            previous = current;
        }
    }
    return count > 200 ? error / count : 1200.0;
}

bool hard_flattens_vibrato() {
    // The input moves between C3 and 90 cents sharp, always closer to C than D.
    const double dry = vibrato_error(0, 0);
    const double smooth = vibrato_error(3, 0);
    const double hard = vibrato_error(3, 1);
    if (dry >= 40.0 && dry <= 50.0 && hard < 12.0 && hard < smooth * 0.6) return true;
    std::fprintf(stderr, "C3 vibrato error: Off %.2f cents, Smooth %.2f, Hard %.2f\n", dry, smooth, hard);
    return false;
}

bool noise_and_reset(u32 retune, i32 attenuation, const VocalChoices& extra = {}) {
    reset_input();
    prepare_input(2, retune, 15, 0, extra);
    u32 noise = 42;
    i32 ring[2048] = {};
    i32 stereo[2 * block_frames];
    for (u32 start = 0; start < 256 * block_frames; start += block_frames) {
        for (u32 i = 0; i < block_frames; ++i) {
            noise = noise * 1664525u + 1013904223u;
            const i32 value = (static_cast<i32>(noise >> 2) - 536870912) / attenuation;
            ring[(start + i) & 2047] = value;
            stereo[2 * i] = value;
            stereo[2 * i + 1] = -value;
        }
        process_input(stereo);
        for (u32 i = 0; i < block_frames; ++i) {
            const u32 frame = start + i;
            const i32 expected = frame >= delay ? ring[(frame - delay) & 2047] : 0;
            if (!expect(stereo[2 * i] == expected && stereo[2 * i + 1] == -expected, "unpitched input stays dry"))
                return false;
        }
    }
    reset_input();
    for (u32 block = 0; block < 32; ++block) {
        for (auto& sample : stereo) sample = 0;
        process_input(stereo);
        for (auto sample : stereo)
            if (!expect(sample == 0, "reset drops old audio")) return false;
    }
    return true;
}

struct Bin {
    double frequency, real = 0, imaginary = 0;
    explicit Bin(double hz) : frequency(hz) {}
    void add(i32 value, u32 frame) {
        const double phase = tau * frequency * frame / sample_rate;
        real += value * std::cos(phase);
        imaginary += value * std::sin(phase);
    }
    double power() const { return real * real + imaginary * imaginary; }
};

bool harmonizes(double lead, double expected, double unwanted, u32 choice) {
    reset_input();
    prepare_input(0, 0, 15, 0xab5, {{choice, 3, 0, 0}});
    Bin melody(lead), harmony(expected), wrong(unwanted);
    bool stereo_ok = true;
    for (u32 start = 0; start < 81920; start += block_frames) {
        i32 stereo[2 * block_frames];
        for (u32 frame = 0; frame < block_frames; ++frame) {
            stereo[2 * frame] = 0;
            stereo[2 * frame + 1] = tone(lead, start + frame) / 512;
        }
        process_input(stereo);
        if (start < 16384) continue;
        for (u32 frame = 0; frame < block_frames; ++frame) {
            stereo_ok &= stereo[2 * frame] == 0;
            melody.add(stereo[2 * frame + 1], start + frame);
            harmony.add(stereo[2 * frame + 1], start + frame);
            wrong.add(stereo[2 * frame + 1], start + frame);
        }
    }
    return expect(stereo_ok, "harmony preserves channel separation") &&
        expect(harmony.power() > melody.power() * 0.03 && melody.power() > harmony.power(),
               "one audible harmony with the lead still in front") &&
        expect(harmony.power() > wrong.power() * 6.0, "harmony follows the chosen scale or double");
}

bool stacks_harmonies(u32 choice, Bin* voices, u32 count, u32 mode = 0, u32 mask = 0xab5) {
    constexpr double c4 = 261.625565;
    reset_input();
    prepare_input(mode, 0, 15, mask, {{choice, 7, 0, 0}});
    Bin lead(c4);
    for (u32 start = 0; start < 81920; start += block_frames) {
        i32 stereo[2 * block_frames];
        for (u32 frame = 0; frame < block_frames; ++frame) {
            const double phase = tau * c4 * (start + frame) / sample_rate;
            stereo[2 * frame] = 0;
            stereo[2 * frame + 1] = static_cast<i32>(1000000 * std::sin(phase));
        }
        process_input(stereo);
        if (start < 16384) continue;
        for (u32 frame = 0; frame < block_frames; ++frame) {
            const i32 sample = stereo[2 * frame + 1];
            lead.add(sample, start + frame);
            for (u32 i = 0; i < count; ++i) voices[i].add(sample, start + frame);
        }
    }
    for (u32 i = 0; i < count; ++i)
        if (!expect(voices[i].power() > lead.power() * 0.15, "each stacked voice is audible")) return false;
    return true;
}

bool mono_matches_stereo_renderer() {
    static Tuner optimized, reference;
    for (u32 harmony = 1; harmony <= 7; ++harmony) {
        optimized.reset();
        reference.reset();
        for (u32 block = 0; block < 576; ++block) {
            const u32 tune = block < 288 ? 3 : 0;
            optimized.prepare(tune, 1, 15, 0xab5, harmony, 7);
            reference.prepare(tune, 1, 15, 0xab5, harmony, 7);
            i32 stereo[2 * block_frames], expected[2 * block_frames];
            for (u32 frame = 0; frame < block_frames; ++frame) {
                const i32 left = tone(131.0, block * block_frames + frame) / 512;
                stereo[2 * frame] = left;
                stereo[2 * frame + 1] = block >= 200 && block < 240 ? left / 2 : left;
            }
            // A single unequal sample must also invalidate the delay history.
            if (block == 400) stereo[1] ^= 1;
            std::memcpy(expected, stereo, sizeof(stereo));
            optimized.process(stereo);
            reference.process<false>(expected);
            if (!expect(std::memcmp(stereo, expected, sizeof(stereo)) == 0,
                        "mono and stereo rendering agree through channel changes")) return false;
        }
    }
    return true;
}

bool hard_lock_has_no_sharp_edge() {
    constexpr i32 amplitude = 1000000;
    i32 snap_peak = 0, relock_peak = 0;
    for (u32 trial = 0; trial < 8; ++trial) {
        reset_input();
        double phase = trial * tau / 8;
        i32 previous = 0, older = 0;
        for (u32 block = 0; block < 238; ++block) {
            prepare_input(block < 96 ? 3 : 4, 1, 15, 0);
            i32 stereo[2 * block_frames];
            for (u32 frame = 0; frame < block_frames; ++frame) {
                phase += tau * (block < 160 ? 309.0 : 383.0) / sample_rate;
                const i32 sample = static_cast<i32>(amplitude * std::sin(phase));
                stereo[2 * frame] = stereo[2 * frame + 1] = sample;
            }
            process_input(stereo);
            for (u32 frame = 0; frame < block_frames; ++frame) {
                const i32 sample = stereo[2 * frame];
                // Second difference highlights a sharp edge without counting
                // the steady slope of a sine as a click.
                const i32 edge = std::abs(sample - 2 * previous + older);
                if (block >= 96 && block < 104 && edge > snap_peak) snap_peak = edge;
                if (block >= 170 && edge > relock_peak) relock_peak = edge;
                older = previous;
                previous = sample;
            }
        }
    }
    return expect(snap_peak < 2600, "Hard retune changes target without a sharp edge") &&
        expect(relock_peak < 5500, "Hard retune reacquires a new note without a sharp edge");
}

double dynamics_level(double frequency, i32 amplitude, const VocalChoices& extra) {
    reset_input();
    prepare_input(0, 0, 15, 0, extra);
    double energy = 0;
    for (u32 start = 0; start < 16384; start += block_frames) {
        i32 stereo[2 * block_frames];
        for (u32 frame = 0; frame < block_frames; ++frame) {
            const double phase = tau * frequency * (start + frame) / sample_rate;
            stereo[2 * frame] = static_cast<i32>(amplitude * std::sin(phase));
            stereo[2 * frame + 1] = 0;
        }
        process_input(stereo);
        if (start >= 8192)
            for (u32 frame = 0; frame < block_frames; ++frame)
                energy += static_cast<double>(stereo[2 * frame]) * stereo[2 * frame];
    }
    return std::sqrt(energy);
}
}

// Sweep across the A4/Bb4 boundary with a small 5 Hz wobble, then sing
// the next note clearly. Count cycles rendered on the wrong side of the midpoint.
bool boundary_test(u32 amount, bool descending) {
    reset_input();
    prepare_input(2, 0, amount, 0);
    i32 stereo[2 * block_frames];
    double phase = 0, last = 0, total = 0;
    int count = 0, wrong = 0;
    i32 prev = 0;
    for (u32 start = 0; start < 2 * sample_rate; start += block_frames) {
        for (u32 i = 0; i < block_frames; ++i) {
            const double t = (start + i) / sample_rate;
            double cents = t < 0.25 ? 0 : t < 1.5 ? 50 + 8 * std::sin(tau * 5 * t) : 100;
            if (descending) cents = 100 - cents;
            phase += tau * 440 * std::exp2(cents / 1200) / sample_rate;
            stereo[2*i] = stereo[2*i+1] = static_cast<i32>(peak *
                (0.34 * std::sin(phase) + 0.13 * std::sin(2*phase) + 0.06 * std::sin(3*phase)));
        }
        process_input(stereo);
        for (u32 i = 0; i < block_frames; ++i) {
            const i32 v = stereo[2*i];
            if (prev <= 0 && v > 0) {
                const double crossing = start + i - 1 + double(-prev) / (v - prev);
                if (last > 0) {
                    const double cents = 1200 * std::log2(sample_rate / (crossing - last) / 440);
                    if (crossing > 0.55 * sample_rate && crossing < 1.45 * sample_rate)
                        wrong += descending ? cents < 50 : cents > 50;
                    if (crossing > 1.85 * sample_rate) {
                        total += std::abs(cents - (descending ? 0 : 100));
                        ++count;
                    }
                }
                last = crossing;
            }
            prev = v;
        }
    }
    std::printf("amount %u descending %d, wrong cycles %d, final error %.2f cents\n",
                amount, descending, wrong, total / count);
    return expect(count > 55 && wrong < 5 && total / count < 4, "hold boundary and follow a real step");
}

// An off-pitch singer exposes whether the backing tracks the mic or the
// actual lead. Measure both frequency hypotheses on the rendered audio.
bool follows_lead(u32 choice, u32 amount, u32 hard, double interval, double stale) {
    constexpr double input = 432;
    const double lead = input + (440 - input) * amount / 15.0;
    Bin expected(lead * interval), unwanted(stale), melody(lead);
    reset_input();
    prepare_input(3, hard, amount, 0, {{choice, 5, 0, 0}});
    for (u32 start = 0; start < 110272; start += block_frames) {
        i32 stereo[2 * block_frames];
        for (u32 i = 0; i < block_frames; ++i)
            stereo[2*i] = stereo[2*i+1] = tone(input, start + i) / 512;
        process_input(stereo);
        if (start < 22080) continue;
        for (u32 i = 0; i < block_frames; ++i) {
            expected.add(stereo[2*i], start+i);
            unwanted.add(stereo[2*i], start+i);
            melody.add(stereo[2*i], start+i);
        }
    }
    const double ratio = expected.power() / (unwanted.power() + 1);
    std::printf("Harmony %u at %u/15, desired vs stale %.1f dB\n", choice, amount, 10 * std::log10(ratio));
    return expect(expected.power() > 0.1 * melody.power() && ratio > 10, "harmony tracks corrected lead");
}

// Tune off isolates the rendered harmony tail. Measure time to exact dry
// passthrough after an interval jump, before the next note takes over.
bool release_test(u32 hard) {
    reset_input();
    i32 history[2048] = {};
    int first_dry = -1;
    double phase = 0;
    for (int block = 0; block < 240; ++block) {
        prepare_input(0, hard, 15, 0xab5, {{7, 7, 0, 0}});
        i32 stereo[2 * block_frames];
        for (u32 i = 0; i < block_frames; ++i) {
            phase += tau * (block < 180 ? 220 : 330) / sample_rate;
            const i32 v = static_cast<i32>(1000000 * std::sin(phase));
            history[(block * block_frames + i) & 2047] = v;
            stereo[2*i] = stereo[2*i+1] = v;
        }
        process_input(stereo);
        // The last frame of the release ramp is dry. The next block
        // may already start the attack for the new note.
        const u32 last = block_frames - 1;
        const bool dry = stereo[2*last] == history[(block * block_frames + last - delay) & 2047];
        if (block == 179 && dry) return expect(false, "choir active before jump");
        if (block >= 180 && dry && first_dry < 0) first_dry = block - 180;
    }
    std::printf("Jump to dry, hard %u: %d blocks\n", hard, first_dry);
    return expect(first_dry >= 0 && first_dry <= (hard ? 20 : 32), "distant note clears stale harmony");
}

int main() {
    bool ok = true;
    for (u32 mask = 1; mask < 4096; ++mask) {
        Keyboard held = {};
        u32 n = 0, count = 0;
        for (u32 i = 0; i < 12; ++i) if (mask & (1u << i)) {
            held.note({0, 60+i, 100, true});
            ++n;
        }
        if (n <= 4) ok &= expect(Keyboard::decode(held.encode(1), count) == mask && count == n, "chord");
    }
    activity({1, 60, 100, true});
    activity({1, 72, 100, true});
    activity({1, 60, 0, false});
    ok &= expect(keyboard.encode(1) == 1, "duplicate pitch class");
    activity({1, 72, 0, false});
    u32 count;
    ok &= expect(Keyboard::decode(keyboard.encode(1), count) == 0xab5 && !count, "release");
    Bin held[] = {Bin(329.627557), Bin(195.997718), Bin(246.94165)};
    ok &= stacks_harmonies(0, held, 3, 35, 0x891);
    ok &= tunes(432.0, 440.0, false);
    ok &= tunes(451.0, 440.0, true);
    ok &= tunes(440.0, 440.0, true);
    ok &= tunes(81.0, 82.40689, false);
    ok &= tunes(850.0, 830.609395, true);
    ok &= tunes(313.0, 329.627557, false, 3, 1);   // Eb resolves up to E in C major.
    ok &= tunes(309.0, 293.664768, true, 24, 1);  // Eb resolves down to D in A minor.
    ok &= tunes(329.0, 329.627557, true, 21, 1);  // E belongs to F# minor.
    ok &= tunes(80.0, 82.40689, false, 3, 1);    // Near the bottom of the tracked range.
    ok &= tunes(264.0, 277.182631, true, 21, 1);  // C resolves to C# in F# minor.
    ok &= tunes(313.0, 329.627557, false, 1, 1, 15, 0xab5);  // Auto with C-major Brain mask.
    ok &= tunes(432.0, 440.0, true, 2, 1, 15, 0, 64);        // Quiet mic input.
    ok &= tunes(313.0, 329.627557, false, 3, 0, 15, 0, 512);  // Aux mixer gain uses nine bits of headroom.
    ok &= tunes(313.0, 329.627557, true, 3, 1, 15, 0, 8192);  // Quiet voice after the mixer.
    ok &= tunes(432.0, 436.266667, true, 2, 1, 8);
    ok &= hard_flattens_vibrato();
    for (u32 amount : {15u, 12u}) {
        ok &= boundary_test(amount, false);
        ok &= boundary_test(amount, true);
    }
    ok &= tunes(432.0, 438.4, false, 2, 0, 12);
    const double natural = vibrato_error(3, 0, 10);
    std::printf("vibrato mean absolute cents Smooth %.2f Smooth 67%% %.2f Hard %.2f\n",
                vibrato_error(3, 0), natural, vibrato_error(3, 1));
    ok &= expect(natural > vibrato_error(3, 0) && natural < 40, "Lower Smooth amount preserves more pitch movement");
    ok &= mono_matches_stereo_renderer();
    ok &= noise_and_reset(0, 1);
    ok &= noise_and_reset(1, 512);
    ok &= noise_and_reset(0, 512, {{1, 4, 0, 0}});
    ok &= harmonizes(293.664768, 349.228231, 369.994423, 1); // D to F, a minor third.
    ok &= harmonizes(329.627557, 391.995436, 415.304698, 1); // E to G in C major.
    ok &= harmonizes(329.627557, 261.625565, 277.182631, 2); // E to C.
    ok &= harmonizes(440.0, 441.812744, 444.0, 3);
    Bin thirds[] = {Bin(220.0), Bin(329.627557)};
    Bin triad[] = {Bin(329.627557), Bin(391.995436)};
    Bin octaves[] = {Bin(130.812783), Bin(523.251131)};
    Bin choir[] = {Bin(130.812783), Bin(329.627557), Bin(391.995436)};
    ok &= stacks_harmonies(4, thirds, 2);
    ok &= stacks_harmonies(5, triad, 2);
    ok &= stacks_harmonies(6, octaves, 2);
    ok &= stacks_harmonies(7, choir, 3);
    static_assert(live_input::valid_controls(input_controls), "packed settings must fit");
    static_assert(input_controls.rows[0].count == 30, "all Tune modes visible");
    static_assert(input_controls.rows[3].count == 11 && input_controls.rows[4].initial == 4,
                  "harmony has all voicings and starts audible");
    for (u32 mode = 0; mode < 30; ++mode) {
        u32 c[] = {mode, 1, 7, 1, 6, 1, 1};
        const u32 idle = keyboard_options(c, 12);
        ok &= expect((idle & 1023) == Keyboard::start(5) + (mode == 1 ? 12 : 25 + mode), "idle lead");
        activity({0, 60, 120, true});
        const u32 live = keyboard_options(c, 12);
        ok &= expect((live & 1023) == 1 && (live >> 10) == (idle >> 10), "held controls");
        activity({0, 60, 0, false});
        ok &= expect(keyboard_options(c, 12) == idle, "restore lead on release");
    }
    Bin close[] = {Bin(174.614116), Bin(220), Bin(329.627557)};
    Bin wide[] = {Bin(130.812783), Bin(220), Bin(391.995436)};
    Bin minor[] = {Bin(174.614116), Bin(207.652349), Bin(311.126984)};
    ok &= stacks_harmonies(8, close, 3, 1, 0);
    ok &= stacks_harmonies(9, wide, 3, 3);
    ok &= stacks_harmonies(8, minor, 3, 15, 0);
    for (u32 mode = 27; mode <= 29; ++mode) {
        const double ratio = std::exp2((3.0 + 2.0 * (mode - 27)) / 12);
        ok &= tunes(163, 163 * ratio, true, mode, 0);
        ok &= tunes(237, 237 * ratio, false, mode, 1);
    }
    ok &= hard_lock_has_no_sharp_edge();
    const double detune = std::exp2(7.0 / 1200);
    ok &= follows_lead(3, 15, 1, detune, 432 * detune);
    ok &= follows_lead(3, 10, 0, detune, 432 * detune);
    ok &= follows_lead(1, 8, 0, std::exp2(3.0 / 12), 523.251131);
    ok &= release_test(1);
    ok &= release_test(0);
    ok &= expect(dynamics_level(220, 3000000, {{0, 0, 1, 0}}) <
                 dynamics_level(220, 3000000, {}) * 0.68, "compressor tames loud vowels");
    ok &= expect(dynamics_level(220, 500000, {{0, 0, 1, 0}}) ==
                 dynamics_level(220, 500000, {}), "compressor leaves quiet vowels intact");
    ok &= expect(dynamics_level(9500, 300000, {{0, 0, 0, 1}}) <
                 dynamics_level(9500, 300000, {}) * 0.8, "de-esser reduces the high band");
    ok &= expect(dynamics_level(220, 300000, {{0, 0, 0, 1}}) ==
                 dynamics_level(220, 300000, {}), "de-esser leaves vowels intact");
    i32 dry[2 * block_frames], output[2 * block_frames];
    for (u32 i = 0; i < 2 * block_frames; ++i) dry[i] = output[i] = tone(432, i);
    prepare_input(0, 1, 15, 0);
    process_input(output);
    for (u32 i = 0; i < 2 * block_frames; ++i) ok &= expect(dry[i] == output[i], "Off is undelayed bypass");
    prepare_input(2, 1, 0, 0);
    process_input(output);
    for (u32 i = 0; i < 2 * block_frames; ++i) ok &= expect(dry[i] == output[i], "Zero amount is undelayed bypass");
    return ok ? 0 : 1;
}
