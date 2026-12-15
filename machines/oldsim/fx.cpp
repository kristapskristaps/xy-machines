#include "core.h"
#include "tables.h"
#include <opxy/q31.hpp>

namespace oldsim {
namespace {
using opxy::i32;
using opxy::u32;
const i32 one = 134217728; // Internal Q27 audio leaves headroom for
                           // interpolation and filters.
const i32 full = 2147483647;
const i32 base_delay = 512 * 65536;
const i32 half = 1073741824;

i32 mul(i32 a, i32 b) { return opxy::q31::multiply(a, b); }
i32 blend(i32 a, i32 b, i32 fraction) { return a + mul(b - a, fraction); }
i32 coefficient(i32 value, i32 target) {
    const i32 difference = target - value;
    return difference >= -32 && difference <= 32 ? target : blend(value, target, 134217728);
}
u32 random(State &s) {
    u32 x = s.random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return s.random = x;
}
i32 noise_audio(u32 &seed) {
    seed = seed * 1664525u + 1013904223u;
    return static_cast<i32>(seed >> 4) - one;
}
i32 random_audio(State &s) { return static_cast<i32>(random(s) >> 4) - one; }
i32 smooth_random(State &s, i32 *memory, i32 rate) {
    memory[0] = blend(memory[0], random_audio(s), rate);
    memory[1] = blend(memory[1], memory[0], rate);
    return memory[1];
}

// Frequency-shaped saturation: two low-cost record poles focus nonlinear
// compression on the body of the sound. The complementary band retains its
// detail. Removing high-frequency energy BEFORE the nonlinearity controls
// foldback; filtering a distorted output could not undo it.
i32 shape(i32 input) {
    // The record poles are convex, and maximum drive is 3.5. The table's
    // +/-4 domain therefore also covers every full-scale transient.
    const u32 position = static_cast<u32>(input + 4 * one), index = position >> 20;
    const i32* segment = tanh_curve + index;
    return segment[0] + mul(segment[1] - segment[0], static_cast<i32>((position & 1048575) << 11));
}
i32 maximum_change(i32 input) {
    const u32 position = static_cast<u32>(input + one);
    const i32* segment = full_curve + (position >> 18);
    return segment[0] + mul(segment[1] - segment[0], static_cast<i32>((position & 262143u) << 13));
}
void saturate_maximum(i32 *input, i32 *line, State &s, u32 channel) {
    i32 record0 = s.record[channel][0], record1 = s.record[channel][1];
    for (u32 i = 0; i < 64; ++i) {
        const i32 clean = input[i] >> 4;
        record0 = blend(record0, clean, 485819789);
        record1 = blend(record1, record0, 485819789);
        line[i] = clean + maximum_change(record1);
    }
    s.record[channel][0] = record0;
    s.record[channel][1] = record1;
}
template <bool moving>
void saturate(i32 *input, i32 *line, State &s, u32 channel, i32 drive_step, i32 makeup_step,
              i32 amount_step) {
    i32 record0 = s.record[channel][0], record1 = s.record[channel][1];
    i32 drive = s.drive, makeup = s.makeup, amount = s.amount;
    for (u32 i = 0; i < 64; ++i) {
        if (moving) {
            drive += drive_step;
            makeup += makeup_step;
            amount += amount_step;
        }
        const i32 clean = input[i] >> 4;
        record0 = blend(record0, clean, 485819789);
        record1 = blend(record1, record0, 485819789);
        const i32 colored = mul(shape(mul(record1, drive) * 8), makeup);
        const i32 change = colored - record1;
        line[i] = clean + mul(change, amount);
    }
    s.record[channel][0] = record0;
    s.record[channel][1] = record1;
}
void saturation_block(i32 *input, i32 *line, State &s, u32 channel, i32 drive_step, i32 makeup_step,
                      i32 amount_step) {
    if (drive_step || makeup_step || amount_step)
        saturate<true>(input, line, s, channel, drive_step, makeup_step, amount_step);
    else if (s.amount >= full - 15 && s.amount == s.controls[2] && s.drive >= full_drive - 8 &&
             s.makeup == full_makeup)
        saturate_maximum(input, line, s, channel);
    else
        saturate<false>(input, line, s, channel, 0, 0, 0);
}

i32 sample(const i32 *line, u32 write, u32 written, u32 age) {
    return age > written ? 0 : line[(write - age) & (line_frames - 1)];
}

i32 cubic(i32 a, i32 b, i32 c, i32 d, i32 f) {
    const i32 c1 = (c - a) >> 1;
    const i32 c3 = ((d - a) >> 1) + ((3 * (b - c)) >> 1);
    const i32 c2 = c - b - c1 - c3;
    return b + mul(f, c1 + mul(f, c2 + mul(f, c3)));
}
// Four-point cubic Hermite interpolation. Fractional delay has 16 fractional
// bits; all taps stay behind the writer, including at maximum wow and snag.
template <bool complete> i32 tap(const i32 *line, u32 write, u32 written, i32 delay) {
    const u32 age = static_cast<u32>(delay) >> 16;
    const i32 f = static_cast<i32>((static_cast<u32>(delay) & 65535) << 15);
    if (!complete && !f)
        return sample(line, write, written, age);
    if (!complete && written < age - 1)
        return 0;
    i32 a, b, c, d;
    if (complete || written >= age + 2) {
        const i32 *const p = line + ((write - age - 2) & (line_frames - 1));
        d = p[0];
        c = p[1];
        b = p[2];
        a = p[3];
    } else {
        a = sample(line, write, written, age - 1);
        b = sample(line, write, written, age);
        c = sample(line, write, written, age + 1);
        d = sample(line, write, written, age + 2);
    }
    return cubic(a, b, c, d, f);
}
template <bool complete>
__attribute__((noinline)) void delay_block(i32 *out, const i32 *line, u32 write, u32 written,
                                           i32 delay, i32 step) {
    if (!step && !(delay & 65535)) {
        const u32 age = static_cast<u32>(delay) >> 16;
        for (u32 i = 0; i < 64; ++i)
            out[i] = complete ? line[(write + i - age) & (line_frames - 1)]
                              : sample(line, write + i, written + i, age);
    } else if (complete) {
        // Fold the advancing writer into the read phase. Unsigned wrapping is
        // exact because the ring length divides the phase accumulator's range.
        u32 phase = static_cast<u32>(delay + step) - (write - 2) * 65536u;
        const u32 advance = static_cast<u32>(step) - 65536u;
        for (u32 i = 0; i < 64; ++i) {
            const i32 *p = line + ((0u - (phase >> 16)) & (line_frames - 1));
            const i32 f = static_cast<i32>((phase & 65535u) << 15);
            out[i] = cubic(p[3], p[2], p[1], p[0], f);
            phase += advance;
        }
    } else {
        for (u32 i = 0; i < 64; ++i) {
            delay += step;
            out[i] = tap<complete>(line, write + i, written + i, delay);
        }
    }
}
i32 output(i32 value) {
    // Saturating scale-up avoids data-dependent clipping branches. Only the
    // negative clipped endpoint differs from the old limiter, by one Q31 LSB.
    value = opxy::q31::add(value, value);
    value = opxy::q31::add(value, value);
    value = opxy::q31::add(value, value);
    return opxy::q31::add(value, value);
}
// A bounded cubic after the record filter. The input is Q26. At either
// knee (+/-0.25) the slope falls to zero. The output stays within +/-0.5.
// Use the high-drive blend only on colored models, before the dry crossfade.
inline i32 overload(i32 x) {
    constexpr i32 knee = one / 8;
    const i32 limited = x < -knee ? -knee : x > knee ? knee : x;
    const i32 scaled = limited * 64;
    return 3 * limited - 4 * mul(limited, mul(scaled, scaled));
}

// One shared event per block at most. Most are small grains. The slower
// pressure pulse is rarer, with a different decay and a slightly off-centre image.
void surface_event(State &s, i32 noise, i32 wear) {
    u32 r = s.dust_seed;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    s.dust_seed = r;
    s.fleck_frame = 64;
    if (!s.vinyl || !noise || s.stride) return;
    const u32 chance = 16 + (static_cast<u32>(noise) >> 25) + (static_cast<u32>(wear) >> 26);
    // A rougher patch passes under the stylus once per revolution.
    // It changes the chance of ticks without repeating a fixed click.
    const u32 density = (s.platter >> 29) == 3 ? 3 * chance : chance;
    if ((r >> 20) >= density) return;
    s.fleck_frame = r & 63;
    s.heavy = (r >> 20) < 5;
    const i32 size = static_cast<i32>((r >> 8) & 4095);
    const i32 level = s.heavy ? 95000000 + size * 9000 : 24000000 + (size * size) * 5;
    const i32 pulse = r & 64 ? level : -level;
    const u32 near = (r >> 7) & 1;
    s.fleck[near] = pulse;
    s.fleck[1 - near] = pulse - pulse / 8;
}

// Keep the continuous surface quiet. Short grains follow recent music
// peaks instead of the much smaller hiss gain. Only process active grains.
void crackle(State &s, i32 *left, i32 *right, i32 peak, i32 wet) {
    const i32 tail = s.recent_peak < 256 ? 0 : s.recent_peak - (s.recent_peak >> 8);
    s.recent_peak = peak > tail ? peak : tail;
    if (!s.vinyl || !s.controls[6] || !wet) {
        s.stride = 0;
        return;
    }
    u32 start = 0;
    if (s.fleck_frame < 64) {
        start = s.fleck_frame;
        s.cursor = 0;
        s.stride = s.heavy ? 1 : 2 + ((s.dust_seed >> 9) & 3);
    }
    if (!s.stride) return;
    const i32 control = s.controls[6];
    // Linear ride from zero, capped near 9% of the recent music peak.
    const i32 amount = control - control / 4;
    const i32 level = mul(mul(mul(s.recent_peak, amount), wet), s.vinyl);
    const i32 l = mul(s.fleck[0] * 16, level * 2);
    const i32 r = mul(s.fleck[1] * 16, level * 2);
    for (u32 i = start; i < 64; ++i) {
        const i32 pulse = needle[s.cursor];
        left[i] = opxy::q31::add(left[i], mul(pulse, l));
        right[i] = opxy::q31::add(right[i], mul(pulse, r));
        s.cursor += s.stride;
        if (s.cursor >= 192) {
            s.stride = 0;
            break;
        }
    }
}

inline i32 surface_sample(State &s, u32 ch, i32 white) {
    // Limit both extremes of tape hiss. Age gently darkens the noise
    // alongside the recording. No isolated impulse generator on tape.
    i32 air = 0;
    if (s.vinyl != full) {
        s.tape_air[ch] = blend(s.tape_air[ch], white, s.air_tone);
        s.tape_base[ch] += (s.tape_air[ch] - s.tape_base[ch]) >> 4;
        air = s.tape_air[ch] - s.tape_base[ch];
    }
    if (!s.vinyl) return air;
    s.groove[ch] += (white / 6 - s.groove[ch]) >> 2;
    s.rumble[ch] += (s.groove[ch] - s.rumble[ch]) >> 5;
    const i32 groove = s.groove[ch] - s.rumble[ch];
    return s.vinyl == full ? groove : blend(air, groove, s.vinyl);
}

// Two-pole recorder voicing: one bandwidth pole, one low-band shelf/cut.
// The retained low-band gain is stored at half scale so every coefficient stays
// positive and model changes interpolate safely. Gain and Dry are folded into
// the block-rate gate target, avoiding another multiply per audio sample.
template <unsigned noise_mode>
__attribute__((noinline)) void color_block(i32 *out, State &s, u32 ch, i32 hp, i32 lp,
                                           i32 bass_gain, i32 gate_step, i32 hiss_step) {
    i32 low = s.low[ch][0], bass = s.dc[ch], gate = s.gate[ch], hiss = s.hiss;
    u32 seed = s.noise_random;
    for (u32 i = 0; i < 64; ++i) {
        gate += gate_step;
        if (noise_mode == 2)
            hiss += hiss_step;
        low = blend(low, out[i], lp);
        // The second pole follows tape wear independently of input drive.
        i32 playback = low;
        if (s.tape_lp) {
            s.low[ch][1] = blend(s.low[ch][1], low, s.tape_lp);
            playback = s.low[ch][1];
        } else {
            s.low[ch][1] = low;
        }
        bass = blend(bass, playback, hp);
        const i32 colored = ((playback - bass) >> 1) + mul(bass, bass_gain);
        const i32 body = s.grit ? blend(colored, overload(colored), s.grit) : colored;
        i32 value = mul(body, gate) * 4;
        if (noise_mode == 1 || (noise_mode == 2 && hiss)) {
            const i32 white = noise_audio(seed);
            const i32 texture = surface_sample(s, ch, white);
            value += mul(texture, hiss * 16);
        }
        out[i] = output(value);
    }
    s.low[ch][0] = low;
    s.dc[ch] = bass;
    s.noise_random = seed;
}

void plain_block(i32 *out, State &s, u32 ch, i32 gate_step, i32 hiss_step) {
    i32 gate = s.gate[ch], hiss = s.hiss;
    u32 seed = s.noise_random;
    const i32 last = out[63];
    if (!hiss && !hiss_step && gate == half && !gate_step) {
        for (u32 i = 0; i < 64; ++i)
            out[i] = output(out[i]);
    } else {
        for (u32 i = 0; i < 64; ++i) {
            gate += gate_step;
            hiss += hiss_step;
            i32 value = mul(out[i], gate) * 2;
            if (hiss)
                value += mul(noise_audio(seed), hiss * 16);
            out[i] = output(value);
        }
    }
    s.noise_random = seed;
    s.dc[ch] = 0;
    s.low[ch][0] = s.low[ch][1] = last;
    s.bass[ch] = last;
}

} // namespace

void initialize(State &state) {
    state = State();
    state.random = 0x6e746170;
    state.dust_seed = 0x312f89aa;
    state.noise_random = 0x91a527cd;
    state.delay[0] = state.delay[1] = base_delay;
    state.gate[0] = state.gate[1] = half;
    state.bump = half;
    state.drive = 2 * one;
    state.makeup = full;
    state.gain = one;
    state.lp = full;
    state.wait = 120;
}

void process(State &s, opxy::Buffer buffer, opxy::Channel left, opxy::Channel right,
             opxy::Parameters parameters) {
    if (!buffer.words || buffer.count < buffer_words) {
        for (u32 i = 0; i < opxy::block_frames; ++i)
            left[i] = right[i] = 0;
        return;
    }
    if (!s.ready) {
        for (u32 i = 0; i < 7; ++i)
            s.controls[i] = parameters[i] < 0 ? 0 : parameters[i];
        s.ready = 1;
    }
    for (u32 i = 0; i < 7; ++i)
        s.controls[i] = blend(s.controls[i], parameters[i] < 0 ? 0 : parameters[i], 134217728);
    const i32 wow_amount = mul(s.controls[0], full / 2 + s.controls[0] / 2);
    const i32 flutter_amount = mul(s.controls[1], full / 2 + s.controls[1] / 2);
    const i32 sat = s.controls[2], drive_amount = mul(sat, full / 2 + sat / 2);
    const i32 wear = s.controls[3];
    const i32 wet = full - (parameters[7] < 0 ? 0 : parameters[7]);
    const u32 model = parameters[4] < 0 ? 0 : (static_cast<u32>(parameters[4]) >> 29);
    // Tape age darkens before it starts to snag.
    const i32 fail = model == 2 ? mul(wear, wear) : wear;
    const i32 squeeze = s.controls[5];
    // Detect a common peak before the delay, keeping stereo transients centered.
    // 512 frames of transport give the detector time to catch a kick.
    i32 peak = 0;
    i32 mean = 0;
    if (squeeze || s.controls[6]) {
        for (u32 i = 0; i < 64; ++i) {
            const i32 l = left[i] >> 4, r = right[i] >> 4;
            const i32 a = l < 0 ? -l : l, b = r < 0 ? -r : r;
            mean += (a + b) >> 7;
            if (a > peak) peak = a;
            if (b > peak) peak = b;
        }
    }
    // Above halfway Drive, push the second stage with Squeeze. Avoid
    // changing the original low-drive response and the flat clean path.
    const i32 push = sat > half ? (sat - half) * 2 : 0;
    s.grit = coefficient(s.grit, model ? mul(push, half + squeeze / 2) : 0);
    const i32 base_release = model == 1 ? 16500000 : model == 3 ? 32000000 : 23000000;
    const i32 release = base_release + mul(mul(s.grit, squeeze), 33000000);
    s.envelope = blend(s.envelope, squeeze ? peak : 0, peak > s.envelope ? 640000000 : release);
    // 1.48x makeup at low levels, decreasing smoothly above the knee.
    // Scale the linked detector against recent transients, not the
    // audio itself. Decay over roughly three seconds, with a quiet-input floor.
    const i32 fading = s.reference - (s.reference >> 11);
    s.reference = peak > fading ? peak : fading;
    i32 sensed = s.envelope;
    if (model == 1 && squeeze) {
        const i32 ref = s.reference < 131072 ? 131072 : s.reference;
        const u32 divisor = static_cast<u32>(ref) >> 6;
        const u32 ratio = 2147483647u / divisor;
        const i32 bounded = s.envelope > ref ? ref : s.envelope;
        const i32 normalized = static_cast<i32>((bounded >> 6) * ratio) >> 5;
        if (normalized > sensed) sensed = normalized;
    }
    const u32 over = sensed > one / 12 ? (sensed - one / 12) >> 12 : 0;
    // Q27 gain, rescaled to retain sub-dB resolution without wide division.
    const i32 pressed = static_cast<i32>(3022000000u / (6200 + over)) * 408;
    const i32 level = blend(one, pressed, squeeze);
    const i32 spread = model == 3 ? 210000000 : 0;
    const i32 noise = mul(s.controls[6], s.controls[6]);
    const i32 drive = 2 * one + mul(5 * one, drive_amount);
    // Gentle make-up restores body as the record band compresses; the
    // complementary upper band keeps its original level.
    const i32 makeup =
        s.written && sat == s.amount
            ? s.makeup
            : static_cast<i32>(2147483647u /
                               (16384u + ((static_cast<u32>(drive_amount) >> 16) * 3 / 4))) *
                  16384;
    const Model &model_data = models[model];
    // Keep the bright transient at light drive. Darken the record path
    // progressively before overload, especially on the cassette deck.
    const i32 rolloff = model == 1 ? 200000000 : model == 2 ? 255000000 : 0;
    // Ease toward bypass on model changes. Keep the second pole out of
    // the clean and vinyl paths once settled.
    const i32 head = model == 2 ? 1400000000 - mul(wear, 880000000) : full;
    const i32 next = coefficient(s.tape_lp ? s.tape_lp : full, head);
    s.tape_lp = next == full ? 0 : next;
    const i32 hp = coefficient(s.hp, model_data.hp);
    const i32 lp = coefficient(s.lp, model_data.lp - mul(rolloff, sat));
    const i32 bump = coefficient(s.bump, model_data.bump);
    const i32 target_gain = mul(model_data.gain * 8, level) * 2;
    const i32 gain = model == 1 && squeeze && target_gain < s.gain
        ? blend(s.gain, target_gain, 480000000) : coefficient(s.gain, target_gain);
    i32 wow[2], flutter[2];
    for (u32 ch = 0; ch < 2; ++ch) {
        wow[ch] = smooth_random(s, s.wow[ch], 22000000);
        flutter[ch] = smooth_random(s, s.flutter[ch], model == 1 || model == 2 ? 215000000 : 520000000);
    }
    // The worn dub deck adds a small differential drift.
    const i32 w[2] = {wow[0], blend(wow[0], wow[1], spread)};
    const i32 f[2] = {flutter[0], blend(flutter[0], flutter[1], spread)};
    // A rounded triangle at 33 1/3 RPM, mixed with the irregular transport.
    s.platter += 3462784u;
    const i32 triangle = static_cast<i32>((s.platter & 0x80000000u ? ~s.platter : s.platter)) - half;
    const i32 radius = triangle < 0 ? -triangle : triangle;
    const i32 turn = mul(triangle, full - radius);
    s.vinyl = coefficient(s.vinyl, model == 1 ? full : 0);
    i32 event_envelope = 0;
    if (s.event) {
        if (s.event == 1)
            s.event_scale = full / static_cast<i32>(s.duration);
        const i32 t = s.event_scale * static_cast<i32>(s.event);
        event_envelope = mul(mul(t, full - t), fail) * 4;
        if (++s.event >= s.duration)
            s.event = 0;
    } else if (s.wait) {
        --s.wait;
    } else {
        const u32 density = static_cast<u32>(fail) >> 23;
        s.wait = 55 + (random(s) & 1023) + (255 - density) * 12;
        if (fail > 100000) {
            s.event = 1;
            s.duration = 24 + (random(s) & 127);
            s.kind = random(s) & 3;
        }
    }
    i32 target_delay[2], target_gate[2], step_delay[2], step_gate[2];
    for (u32 ch = 0; ch < 2; ++ch) {
        const i32 tape = (mul(w[ch], wow_amount) / 2048) * 1800;
        const i32 warp = mul(turn, wow_amount) / 64;
        const i32 drift = blend(tape, warp + tape / 10, s.vinyl);
        const i32 twitch = (mul(f[ch], flutter_amount) / 2048) * (model == 1 || model == 2 ? 50 : 28);
        const i32 snag = s.kind & 1 ? mul(event_envelope, 96 * 65536) : 0;
        target_delay[ch] = base_delay + drift + twitch + (s.kind & 2 ? -snag : snag);
        if (target_delay[ch] < 4 * 65536)
            target_delay[ch] = 4 * 65536;
        if (target_delay[ch] > 1500 * 65536)
            target_delay[ch] = 1500 * 65536;
        const i32 loss = s.kind & 1
                             ? static_cast<i32>(opxy::q31::wide(event_envelope, 1717986919) >> 33)
                             : event_envelope - event_envelope / 16;
        const i32 channel_loss = ch && spread ? mul(loss, full - spread / 2) : loss;
        // Flutter carries a little amplitude movement as well as pitch.
        target_gate[ch] =
            full - channel_loss - mul(mul(f[ch] < 0 ? -f[ch] : f[ch], flutter_amount), 250000000);
        target_gate[ch] = target_gate[ch] == full && wet == full
                              ? gain * 8
                              : mul(mul(target_gate[ch], wet), gain * 8);
        step_delay[ch] = (target_delay[ch] - s.delay[ch]) / 64;
        step_gate[ch] = (target_gate[ch] - s.gate[ch]) / 64;
    }
    const i32 drive_step = (drive - s.drive) / 64, makeup_step = (makeup - s.makeup) / 64;
    // A linked 45 ms rise and 230 ms release keep texture behind the
    // music even on a very quiet send. Use the mean, not a single drum peak.
    s.surface = blend(s.surface, mean, mean > s.surface ? 68000000 : 13500000);
    if (!mean && s.surface < 256) s.surface = 0;
    // The groove filter attenuates vinyl more than the tape high-pass.
    const i32 ceiling = blend(s.surface >> 7, s.surface >> 5, s.vinyl);
    const i32 depth = ceiling < 480000 ? ceiling : 480000;
    const i32 amount_step = (sat - s.amount) / 64, hiss = mul(mul(noise, depth), wet);
    surface_event(s, noise, wear);
    // A slow, shallow change in the hiss colour shares the transport drift.
    s.air_tone = coefficient(s.air_tone, 1040000000 - mul(wear, 500000000) + w[0]);
    const i32 hiss_step = (hiss - s.hiss) / 64;
    if (!sat && !s.amount) {
        for (u32 i = 0; i < 64; ++i) {
            buffer.words[s.write + i] = left[i] >> 4;
            buffer.words[line_words + s.write + i] = right[i] >> 4;
        }
        for (u32 ch = 0; ch < 2; ++ch)
            s.record[ch][0] = s.record[ch][1] = 0;
    } else {
        saturation_block(left, buffer.words + s.write, s, 0, drive_step, makeup_step, amount_step);
        saturation_block(right, buffer.words + line_words + s.write, s, 1, drive_step, makeup_step,
                         amount_step);
    }
    if (!s.write)
        for (u32 ch = 0; ch < 2; ++ch)
            for (u32 i = 0; i < 4; ++i)
                buffer.words[ch * line_words + line_frames + i] = buffer.words[ch * line_words + i];
    for (u32 ch = 0; ch < 2; ++ch) {
        i32 *const out = ch ? right : left;
        const i32 *const line = buffer.words + ch * line_words;
        if (s.written >= 1502)
            delay_block<true>(out, line, s.write, s.written, s.delay[ch], step_delay[ch]);
        else
            delay_block<false>(out, line, s.write, s.written, s.delay[ch], step_delay[ch]);
        if (!hp && lp == full && bump == half && gain == one)
            plain_block(out, s, ch, step_gate[ch], hiss_step);
        else if (hiss_step)
            color_block<2>(out, s, ch, hp, lp, bump, step_gate[ch], hiss_step);
        else if (s.hiss)
            color_block<1>(out, s, ch, hp, lp, bump, step_gate[ch], 0);
        else
            color_block<0>(out, s, ch, hp, lp, bump, step_gate[ch], 0);
    }
    crackle(s, left, right, peak, wet);
    s.write = (s.write + 64) & (line_frames - 1);
    s.written = s.written + 64 < line_frames ? s.written + 64 : line_frames;
    s.drive = drive;
    s.makeup = makeup;
    s.amount = sat;
    s.hiss = hiss;
    s.hp = hp;
    s.lp = lp;
    s.bump = bump;
    s.gain = gain;
    for (u32 ch = 0; ch < 2; ++ch) {
        s.delay[ch] = target_delay[ch];
        s.gate[ch] = target_gate[ch];
    }
    // The source mixer supplies Dry. The wet return fades by (1-Dry), making
    // the complete send a level-balanced crossfade rather than an additive mix.
}
} // namespace oldsim
