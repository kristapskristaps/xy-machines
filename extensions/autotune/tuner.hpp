#pragma once
#include <opxy/hardware/AudioFormat.hpp>
#include <opxy/math/Q15.hpp>
#include <opxy/math/Q31.hpp>

namespace opxy { namespace extensions { namespace autotune {

// Run a decimated YIN difference search in small, fixed pieces across audio
// blocks. Pick the first confident trough to avoid favoring octave multiples.
class PitchTracker {
    static constexpr u32 window = 96, minimum_lag = 6, maximum_lag = 81;
    static constexpr u32 snapshot_size = window + maximum_lag;
    static constexpr u32 ring_mask = 255, lags_per_block = 6;
    static constexpr u32 decimation = 8, points_per_block = block_frames / decimation;
    static constexpr u32 range_mask = (ring_mask + 1) / points_per_block - 1;
    static_assert(snapshot_size % points_per_block == 1, "Snapshot has one leading point and whole blocks");

    // Each difference fits in i16, and the window's total fits in u32.
    static u32 squared_distance(const i16* left, const i16* right) {
        u32 total = 0;
        for (u32 i = 0; i < window; ++i) {
            const i32 delta = static_cast<i32>(left[i]) - right[i];
            total += static_cast<u32>(q15::product(delta, delta));
        }
        return total;
    }

    struct Range {
        i32 low, high;
        void include(i32 minimum, i32 maximum) {
            if (minimum < low) low = minimum;
            if (maximum > high) high = maximum;
        }
    };
    struct StereoRange { Range left, right; };

    i32 left_[ring_mask + 1], right_[ring_mask + 1];
    StereoRange ranges_[range_mask + 1];
    alignas(4) i16 snapshot_[snapshot_size + 1], shifted_snapshot_[snapshot_size + 1];
    i32 period_;
    u32 position_, filled_, lag_;
    u32 difference_sum_, previous_sum_, older_sum_;
    i32 previous_difference_, older_difference_;

    void normalize(const i32* channel, u32 output, u32 count, i32 center, u32 shift, i32 gain) {
        for (u32 i = 0; i < count; ++i) {
            const i32 centered = (channel[i] - center) >> shift;
            const i16 sample = static_cast<i16>(q15::product(centered, gain) >> 8);
            snapshot_[output + i] = shifted_snapshot_[output + i + 1] = sample;
        }
    }

    __attribute__((noinline)) bool snapshot() {
        if (filled_ < snapshot_size) return false;
        const u32 first = position_ - snapshot_size;
        const i32 left = left_[first & ring_mask], right = right_[first & ring_mask];
        StereoRange bounds = {{left, left}, {right, right}};
        const u32 first_block = (first + 1) / points_per_block;
        for (u32 i = 0; i < snapshot_size / points_per_block; ++i) {
            const StereoRange& range = ranges_[(first_block + i) & range_mask];
            bounds.left.include(range.left.low, range.left.high);
            bounds.right.include(range.right.low, range.right.high);
        }
        const i32 left_range = bounds.left.high - bounds.left.low;
        const i32 right_range = bounds.right.high - bounds.right.low;
        const bool use_left = left_range >= right_range;
        const i32 range = use_left ? left_range : right_range;
        // Aux mixer headroom makes the scratch signal much quieter than full-scale Q31.
        if (range < 1024) return false;
        const i32* channel = use_left ? left_ : right_;
        const Range& chosen = use_left ? bounds.left : bounds.right;
        const i32 center = (chosen.high + chosen.low) / 2;
        u32 shift = 0;
        while ((range >> shift) > 4095) ++shift;
        const i32 gain = (511 << 8) / (((range >> shift) + 1) / 2);
        // Both alignments let the distance loop read two adjacent samples at a time.
        // The range check and normalization keep both multiply operands within i16.
        const u32 start = first & ring_mask;
        const u32 contiguous = ring_mask + 1 - start;
        const u32 count = contiguous < snapshot_size ? contiguous : snapshot_size;
        normalize(channel + start, 0, count, center, shift, gain);
        normalize(channel, count, snapshot_size - count, center, shift, gain);
        return true;
    }

    bool confident(u32 threshold) const {
        // Evaluate normalized YIN scores only at raw local minima. Compare the
        // same truncated quotients by multiplication where the divisor is nonzero.
        const u32 average = previous_sum_ / (lag_ - 1);
        const u32 numerator = (static_cast<u32>(previous_difference_) >> 5) << 10;
        if (!average || numerator >= threshold * average) return false;
        const u32 older_average = older_sum_ / (lag_ - 2);
        const u32 older_numerator = (static_cast<u32>(older_difference_) >> 5) << 10;
        return !older_average || numerator / average * older_average <= older_numerator;
    }

    static i32 refined_period(u32 lag, i32 before, i32 at, i32 after) {
        // Parabolic interpolation in full-rate Q12 samples.
        i32 slope = before - after;
        i32 curve = before + after - 2 * at;
        while (slope < -65535 || slope > 65535) {
            slope /= 2;
            curve /= 2;
        }
        const i32 offset = curve ? (slope * 16384) / curve : 0;
        return static_cast<i32>(lag) * 32768 + offset;
    }

public:
    void reset() {
        period_ = 0;
        position_ = filled_ = lag_ = 0;
    }

    void push_block(const i32* stereo) {
        StereoRange bounds = {{q31::maximum, -q31::maximum}, {q31::maximum, -q31::maximum}};
        for (u32 i = 0; i < points_per_block; ++i) {
            i32 left = 0, right = 0;
            // The sum of eight reduced samples is a Q29 average.
            for (u32 j = 0; j < decimation; ++j) {
                left += stereo[0] >> 5;
                right += stereo[1] >> 5;
                stereo += 2;
            }
            left_[position_ + i] = left;
            right_[position_ + i] = right;
            bounds.left.include(left, left);
            bounds.right.include(right, right);
        }
        ranges_[position_ / points_per_block] = bounds;
        position_ = (position_ + points_per_block) & ring_mask;
        if (filled_ < snapshot_size) filled_ += points_per_block;
    }

    i32 period() const { return period_; }

    void advance(bool hard) {
        if (!lag_) {
            if (!snapshot()) {
                period_ = 0;
                return;
            }
            lag_ = 1;
            difference_sum_ = older_sum_ = previous_sum_ = 0;
            older_difference_ = previous_difference_ = 0;
        }

        const u32 budget = hard ? lags_per_block * 2 : lags_per_block;
        const u32 threshold = hard ? 245 : 180;
        for (u32 i = 0; i < budget && lag_ <= maximum_lag; ++i, ++lag_) {
            const u32 offset = maximum_lag - lag_;
            const i16* aligned = (offset & 1) ? shifted_snapshot_ + offset + 1 : snapshot_ + offset;
            const i32 difference = static_cast<i32>(squared_distance(
                shifted_snapshot_ + maximum_lag + 1, aligned));
            difference_sum_ += static_cast<u32>(difference) >> 5;
            if (lag_ > minimum_lag && previous_difference_ <= older_difference_ &&
                    previous_difference_ < difference && confident(threshold)) {
                period_ = refined_period(lag_ - 1, older_difference_, previous_difference_, difference);
                lag_ = 0;
                return;
            }
            older_sum_ = previous_sum_;
            previous_sum_ = difference_sum_;
            older_difference_ = previous_difference_;
            previous_difference_ = difference;
        }
        if (lag_ > maximum_lag) {
            period_ = 0;
            lag_ = 0;
        }
    }
};

class Tuner {
    struct Stereo { i32 left, right; };
    static constexpr u32 ring_mask = 2047;
    static constexpr u32 delay = 672;  // 15.24 ms; longer than the largest tracked period.
    static constexpr i32 fade_frames = 384;
    static constexpr i32 double_delay = 336;
    static constexpr u32 history_ready = delay + double_delay + 656;
    static constexpr u32 chromatic = 0xfff;
    static constexpr u32 max_voices = 3;

    struct Voice { u32 phase; i32 speed, shift; };
    struct Voicing { u32 count; i32 degrees[max_voices]; };

    PitchTracker tracker_;
    Stereo history_[ring_mask + 2];
    Stereo harmony_mix_[block_frames];
    Voice harmony_[max_voices];
    u32 cursor_, filled_, phase_;
    u32 mono_frames_;
    i32 period_, speed_, wet_, harmony_gain_;
    i32 note_period_;
    u32 harmony_key_;
    u32 note_;
    u32 pitch_classes_, amount_, harmony_mode_, harmony_blend_, harmony_voice_;
    bool hard_;
    i32 lead_shift_, lift_;

    static const i32* note_periods() {
        // Full-rate Q12 periods of MIDI 36 through 84, referenced to A4 = 440 Hz.
        static constexpr i32 notes[] = {
        2761712, 2606709, 2460405, 2322314, 2191972, 2068946, 1952825,
        1843221, 1739769, 1642124, 1549958, 1462966, 1380856, 1303354,
        1230203, 1161157, 1095986, 1034473, 976413, 921611, 869885,
        821062, 774979, 731483, 690428, 651677, 615101, 580578,
        547993, 517237, 488206, 460805, 434942, 410531, 387490,
        365741, 345214, 325839, 307551, 290289, 273997, 258618,
        244103, 230403, 217471, 205265, 193745, 182871, 172607,
        };
        return notes;
    }

    u32 find_target_note(i32 period) const {
        const i32* notes = note_periods();
        constexpr u32 last = 84 - 36;
        u32 low = 0, high = last;
        while (high - low > 1) {
            const u32 mid = (low + high) / 2;
            if (period >= notes[mid]) high = mid;
            else low = mid;
        }
        // MIDI 36 is C. Find the allowed note on each side of the input.
        while (!(pitch_classes_ & (1u << (low % 12))) && low > 0) --low;
        while (!(pitch_classes_ & (1u << (high % 12))) && high < last) ++high;
        const bool has_low = (pitch_classes_ & (1u << (low % 12))) != 0;
        const bool has_high = (pitch_classes_ & (1u << (high % 12))) != 0;
        // Approximate the geometric midpoint, the boundary in cents.
        // Divide before squaring so even a sparse Brain mask spanning an octave fits.
        const i32 span = (notes[low] - notes[high]) / 32;
        const i32 center = (notes[low] + notes[high]) / 2;
        i32 midpoint = center - (span * span) / (center / 128);
        // Keep an established note through small excursions across a boundary.
        // Period decreases with pitch. Hard stays responsive to deliberate slides.
        if (note_period_ && has_low && has_high) {
            i32 margin = hard_ ? midpoint >> 9 : midpoint >> 7;
            if (!hard_ && amount_ && amount_ < 15) margin += midpoint >> 8;
            if (note_ == low) midpoint -= margin;
            if (note_ == high) midpoint += margin;
        }
        return has_low && (!has_high || period >= midpoint) ? low : high;
    }

    u32 target_note(i32 period) {
        if (period != note_period_) {
            note_ = find_target_note(period);
            note_period_ = period;
            // This quotient depends on the tracker result, not the render phase.
            // Reuse it across blocks of the same search while the controls stay fixed.
            const i32 target = note_periods()[note_];
            // Scale both operands down for widely spaced Brain notes.
            const i32 delta = period - target;
            lead_shift_ = (delta >= -524288 && delta < 524288)
                ? delta * 4096 / (target >> 4) : (delta / 16) * 4096 / (target >> 8);
        }
        return note_;
    }

    i32 interval_shift(u32 lead, i32 degree) const {
        if (!degree) return 270;  // Approximately seven cents for the double.
        const i32 direction = degree > 0 ? 1 : -1;
        const u32 degrees = static_cast<u32>(degree * direction);
        i32 interval = degrees == 2 ? 4 : degrees == 4 ? 7 : 12;
        if (pitch_classes_ != chromatic && degrees < 7) {
            u32 steps = 0;
            for (i32 distance = 1; distance < 12; ++distance) {
                const u32 pitch_class = (static_cast<i32>(lead) + 12 + direction * distance) % 12;
                if ((pitch_classes_ & (1u << pitch_class)) && ++steps == degrees) {
                    interval = harmony_voice_ >= 10 && distance > 6 ? distance - 12 : distance;
                    break;
                }
            }
        }
        // Q16 ratio minus unison, rounded for -12 through +12 semitones.
        // Interval selection depends on the scale degree, not the mic period.
        static constexpr i32 offsets[] = {
            -32768, -30820, -28755, -26568, -24251, -21796, -19195, -16439,
            -13520, -10427, -7150, -3678, 0, 3897, 8026, 12400, 17034,
            21944, 27146, 32657, 38496, 44682, 51236, 58179, 65536,
        };
        return offsets[12 + interval * direction];
    }

    template <bool Mono = false>
    static Stereo blend_weighted(Stereo a, Stereo b, i32 weight) {
        const i32 inverse = q31::maximum - weight;
        // The nonnegative weights sum to Q31 maximum, so neither sum can saturate.
        const i32 left = q31::multiply(a.left, inverse) + q31::multiply(b.left, weight);
        return {left, Mono ? left : q31::multiply(a.right, inverse) + q31::multiply(b.right, weight)};
    }

    static Stereo blend(Stereo a, Stereo b, i32 weight) {
        if (!weight) return a;
        if (weight == q31::maximum) return b;
        return blend_weighted(a, b, weight);
    }

    static i32 fade_weight(i32 frames) {
        const i32 weight = frames * (q31::maximum / fade_frames);
        const i32 squared = q31::multiply(weight, weight);
        return q31::add(squared, 2 * q31::multiply(squared, q31::maximum - weight));
    }

    static i32 phase_reciprocal(i32 period) {
        // Downscale before the product so that an octave-up voice fits in i32.
        return static_cast<i32>(0x80000000u / (period >> 8)) >> 4;
    }

    template <bool Mono>
    Stereo read(u32 cursor, i32 delay_q16) const {
        // The unsigned shift wraps negative offsets by 65536 samples, a
        // multiple of the ring size.
        const u32 newer = cursor - (static_cast<u32>(delay_q16) >> 16);
        const i32 weight = (delay_q16 & 65535) << 15;
        const Stereo* samples = history_ + (newer & ring_mask);
        return weight ? blend_weighted<Mono>(samples[1], samples[0], weight) : samples[1];
    }

    template <bool Mono>
    Stereo shifted_sample(u32 cursor, i32 period, u32 phase) const {
        // The two reads stay one period apart and exchange roles at the phase wrap.
        const i32 weight = static_cast<i32>(phase >> 1);
        if (!weight) return read<Mono>(cursor, 0);
        const i32 tap = q31::multiply(weight, period);
        const Stereo second = read<Mono>(cursor, tap - period);
        return weight == q31::maximum ? second : blend_weighted<Mono>(read<Mono>(cursor, tap), second, weight);
    }

    template <bool Mono>
    void render_shifted(i32* stereo, u32 count, i32 period_step, i32 target_speed) {
        i32 period = period_;
        i32 speed = speed_;
        u32 phase = phase_;
        const i32 speed_step = (target_speed - speed) / static_cast<i32>(block_frames);
        for (u32 frame = 0; frame < count; ++frame) {
            period += period_step;
            const Stereo output = shifted_sample<Mono>(cursor_ + frame - delay, period, phase);
            *stereo++ = output.left;
            *stereo++ = Mono ? output.left : output.right;
            speed += speed_step;
            phase -= static_cast<u32>(speed);
        }
        phase_ = phase;
        period_ = period;
        speed_ = count == block_frames ? target_speed : speed;
    }

    template <bool Mono, bool Accumulate>
    void render_voice(Voice& voice, u32 cursor, i32 period, i32 period_step, i32 weight) {
        u32 phase = voice.phase;
        const u32 speed = static_cast<u32>(voice.speed);
        for (u32 frame = 0; frame < block_frames; ++frame) {
            period += period_step;
            const Stereo sample = shifted_sample<Mono>(cursor + frame, period, phase);
            const i32 left = q31::multiply(sample.left, weight);
            const Stereo weighted = {left, Mono ? left : q31::multiply(sample.right, weight)};
            if (Accumulate) {
                const Stereo previous = harmony_mix_[frame];
                const i32 sum = previous.left + weighted.left;
                harmony_mix_[frame] = {sum, Mono ? sum : previous.right + weighted.right};
            } else {
                harmony_mix_[frame] = weighted;
            }
            phase -= speed;
        }
        voice.phase = phase;
    }

    template <bool Mono>
    void mix_harmony(i32* stereo, i32 period, i32 period_step, const Voicing& preset, i32 next) {
        // The sum of all voice weights is at most Q31 maximum.
        static constexpr i32 voice_weights[] = {q31::maximum, q31::maximum / 2, q31::maximum / 3};
        const i32 voice_weight = voice_weights[preset.count - 1];
        const u32 base_cursor = cursor_ - delay - (preset.degrees[0] == 0 ? double_delay : 0);
        // Render a block per voice so phase, speed and the tap base stay local
        // to the inner loop. The sum still accumulates in preset order.
        render_voice<Mono, false>(harmony_[0], base_cursor, period, period_step, voice_weight);
        for (u32 i = 1; i < preset.count; ++i)
            render_voice<Mono, true>(harmony_[i], base_cursor - 43 * i, period, period_step, voice_weight);

        i32 gain = harmony_gain_ * (1 << 19);
        const i32 gain_step = (next - harmony_gain_) * (1 << 13);
        // A ramp to zero reaches it at the last frame, which already holds the lead.
        const u32 mixed = next ? block_frames : block_frames - 1;
        for (u32 frame = 0; frame < mixed; ++frame) {
            gain += gain_step;
            const Stereo lead = {stereo[0], stereo[1]};
            const Stereo output = blend_weighted<Mono>(lead, harmony_mix_[frame], gain);
            *stereo++ = output.left;
            *stereo++ = Mono ? output.left : output.right;
        }
    }

    // Keep the voice loops out of the lead renderer's register allocation.
    __attribute__((noinline))
    void render_harmony(i32* stereo, i32 period, i32 period_step, u32 lead, bool voiced, bool mono) {
        static constexpr Voicing presets[] = {
            {0, {}},            // off
            {1, {2}},           // third up
            {1, {-2}},          // third down
            {1, {0}},           // double
            {2, {-2, 2}},       // thirds
            {2, {2, 4}},        // triad
            {2, {-7, 7}},       // octaves
            {3, {-7, 2, 4}},    // choir
            {3, {-4, -2, 2}},   // close stack, fifth and third below, third above
            {3, {-7, -2, 4}},   // open stack with octave bass
            {1, {1}}, {2, {1, 2}}, {3, {1, 2, 3}}, // held chord tones
        };
        if (!harmony_gain_ && harmony_voice_ != harmony_mode_) {
            harmony_voice_ = harmony_mode_;
            harmony_key_ = 0;
            for (auto& voice : harmony_) voice = {};
        }
        const bool active = voiced && filled_ == history_ready && harmony_voice_ &&
            harmony_voice_ == harmony_mode_ && harmony_blend_;
        const i32 target = active ? static_cast<i32>(harmony_blend_) * 4096 / 10 : 0;
        const i32 distance = target - harmony_gain_;
        // The lead cannot reacquire a distant note until all old taps are
        // silent. Bound the release to three Hard or six Smooth blocks.
        const i32 release = hard_ ? 956 : 478;  // 70% of 4096 across 3 or 6 blocks
        const i32 next = !target ? (harmony_gain_ > release ? harmony_gain_ - release : 0)
            : distance > -8 && distance < 8 ? target : harmony_gain_ + distance / 4;
        if (!harmony_gain_ && !next) return;
        const Voicing& preset = presets[harmony_voice_];
        if (active) {
            if (lead + 1 != harmony_key_) {
                for (u32 i = 0; i < preset.count; ++i)
                    harmony_[i].shift = interval_shift(lead, preset.degrees[i]);
                harmony_key_ = lead + 1;
            }
            const i32 reciprocal = phase_reciprocal(period);
            // Stack on the actual corrected lead, including its residual
            // vibrato. With tuning off, retain scale-locked backing vocals
            // and keep Double relative to the dry input.
            const i32 base = amount_ ? speed_ :
                preset.degrees[0] ? lead_shift_ * reciprocal / 8 : 0;
            const i32 tuned = reciprocal + base / 8192;
            for (u32 i = 0; i < preset.count; ++i) {
                auto& voice = harmony_[i];
                const i32 speed = base + voice.shift * tuned / 8;
                // Start in tune while silent. Ease changes to an audible voice.
                if (!harmony_gain_) voice.speed = speed;
                else if (hard_) voice.speed += (speed - voice.speed) / 2;
                else voice.speed += (speed - voice.speed) / 4;
            }
        }
        if (mono) mix_harmony<true>(stereo, period, period_step, preset, next);
        else mix_harmony<false>(stereo, period, period_step, preset, next);
        harmony_gain_ = next;
    }

    bool tracking() const { return amount_ || (harmony_mode_ && harmony_blend_); }

public:
    enum class Stage { pitch_input, lead, harmony, pitch_search };

    void reset() {
        tracker_.reset();
        cursor_ = filled_ = phase_ = 0;
        mono_frames_ = 0;
        period_ = speed_ = wet_ = 0;
        note_period_ = harmony_key_ = 0;
        harmony_voice_ = 0;
        harmony_gain_ = 0;
        for (auto& voice : harmony_) voice = {};
    }

    void prepare(u32 mode, u32 retune, u32 amount, u32 automatic_mask,
                 u32 harmony_mode = 0, u32 harmony_blend = 0) {
        constexpr u32 major = 0xab5, minor = 0x5ad;
        const bool was_tracking = tracking();
        const u32 next_amount = mode ? amount : 0;
        if (hard_ != (retune == 1) || next_amount != amount_)
            note_period_ = harmony_key_ = 0;
        amount_ = next_amount;
        // Lift follows speech inflections at a fixed ratio, without note snap.
        lift_ = mode == 27 ? 12400 : mode == 28 ? 21944 : mode == 29 ? 32657 : 0;
        const bool stack = harmony_mode == 8 || harmony_mode == 9;
        const bool keyboard = mode >= 32 && mode <= 35;
        harmony_mode_ = keyboard ? (mode == 32 ? 0 : mode - 23) : harmony_mode < 10 ? harmony_mode : 0;
        harmony_blend_ = harmony_blend;
        if (was_tracking && !tracking()) reset();
        if (!amount_) wet_ = speed_ = phase_ = 0;
        hard_ = retune == 1;
        u32 pitch_classes;
        if (mode >= 3 && mode <= 26) {
            const u32 root = (mode - 3) % 12;
            const u32 intervals = mode <= 14 ? major : minor;
            pitch_classes = ((intervals << root) | (intervals >> (12 - root))) & chromatic;
        } else {
            const u32 mask = automatic_mask & chromatic;
            pitch_classes = keyboard && mask ? mask : stack && mode <= 1 ? (mask && mask != chromatic ? mask : major)
                                  : mode <= 1 && mask ? mask : chromatic;
        }
        if (pitch_classes != pitch_classes_) {
            pitch_classes_ = pitch_classes;
            note_period_ = harmony_key_ = 0;
        }
    }

    template <bool AllowMono = true, typename Timing>
    void process(i32* stereo, Timing& timing) {
        if (!tracking()) return;
        tracker_.push_block(stereo);
        timing.end(Stage::pitch_input);
        const i32 detected = tracker_.period();
        const i32 desired_period = detected << 4;
        const i32 distance = desired_period - period_;
        const bool nearby = period_ && distance >= -period_ / 8 && distance <= period_ / 8;
        if (!wet_ && !harmony_gain_ && desired_period && !nearby) {
            period_ = desired_period;
            phase_ = 0;
            speed_ = 0;
        }
        const bool pitched = detected && (nearby || (!wet_ && !harmony_gain_));
        const i32 period_step = pitched ? (desired_period - period_) / 256 : 0;
        const i32 initial_period = period_;
        if (!pitched && !wet_ && !harmony_gain_) note_period_ = harmony_key_ = 0;
        const u32 note = pitched ? target_note(detected) : 0;
        const bool voiced = pitched && amount_;
        i32 target_speed = speed_;
        if (voiced) {
            const i32 shift = (lift_ ? lift_ : lead_shift_) * static_cast<i32>(amount_) / 15;
            const i32 speed = shift * phase_reciprocal(period_) / 8;
            // Smooth follows sustained drift and lets more vibrato through as
            // Amount falls. Fixed divisors keep this off the software divide path.
            const i32 diff = speed - speed_;
            if (hard_) target_speed = speed;
            else if (amount_ == 15) target_speed += diff / 4;
            else if (amount_ >= 13) target_speed += diff / 8;
            else if (amount_ >= 11) target_speed += diff / 16;
            else target_speed += diff / 32;
        }
        // The cursor is block-aligned. All taps look backward and the ring is
        // longer than the furthest tap plus a block, so writing the block first
        // preserves the same history for every read.
        Stereo* write = history_ + cursor_ + 1;
        i32 unequal = 0;
        for (u32 frame = 0; frame < block_frames; ++frame) {
            write[frame] = {stereo[frame * 2], stereo[frame * 2 + 1]};
            if (AllowMono) unequal |= write[frame].left ^ write[frame].right;
        }
        const u32 next = (cursor_ + block_frames) & ring_mask;
        if (!next) history_[0] = history_[ring_mask + 1];
        // Every tap must see identical channels, including when the source
        // becomes mono again after a stereo block.
        if (AllowMono) {
            if (unequal) mono_frames_ = 0;
            else if (mono_frames_ <= ring_mask) mono_frames_ += block_frames;
        }
        const bool mono = AllowMono && mono_frames_ > ring_mask;

        const u32 fade_step = hard_ ? 2 : 1;
        const i32 to_edge = voiced ? fade_frames - wet_ : wet_;
        const u32 fade_length = to_edge ? (static_cast<u32>(to_edge) - 1) / fade_step : 0;
        const u32 mixed = fade_length < block_frames ? fade_length : block_frames;
        const u32 shifted = voiced ? block_frames : mixed;
        if (shifted) {
            if (mono) render_shifted<true>(stereo, shifted, period_step, target_speed);
            else render_shifted<false>(stereo, shifted, period_step, target_speed);
        }
        if (pitched && !amount_) period_ += period_step * block_frames;

        const i32 wet_step = voiced ? static_cast<i32>(fade_step) : -static_cast<i32>(fade_step);
        i32 wet = wet_;
        for (u32 frame = 0; frame < mixed; ++frame) {
            wet += wet_step;
            const Stereo dry = history_[((cursor_ + frame - delay) & ring_mask) + 1];
            const Stereo tuned = {stereo[frame * 2], stereo[frame * 2 + 1]};
            const Stereo output = blend(dry, tuned, fade_weight(wet));
            stereo[frame * 2] = output.left;
            stereo[frame * 2 + 1] = output.right;
        }
        if (!voiced) {
            const u32 dry_start = filled_ < delay ? delay - filled_ : 0;
            for (u32 frame = shifted; frame < block_frames; ++frame) {
                const Stereo dry = frame < dry_start ? Stereo{0, 0} : history_[((cursor_ + frame - delay) & ring_mask) + 1];
                stereo[frame * 2] = dry.left;
                stereo[frame * 2 + 1] = dry.right;
            }
        }
        wet_ = mixed == block_frames ? wet : voiced ? fade_frames : 0;
        timing.end(Stage::lead);
        if ((harmony_mode_ && harmony_blend_) || harmony_gain_)
            render_harmony(stereo, initial_period, period_step, note, pitched, mono);
        timing.end(Stage::harmony);
        cursor_ = next;
        filled_ += block_frames;
        if (filled_ > history_ready) filled_ = history_ready;
        tracker_.advance(hard_);
        timing.end(Stage::pitch_search);
    }

    template <bool AllowMono = true>
    void process(i32* stereo) {
        struct Untimed { void end(Stage) {} } timing;
        process<AllowMono>(stereo, timing);
    }
};

}}}
