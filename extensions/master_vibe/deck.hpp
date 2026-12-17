#pragma once
#include <opxy/audio.hpp>
#include <opxy/q31.hpp>
namespace opxy {
namespace extensions {
namespace master_vibe {
struct Deck {
  // Audio in Q26, smoothed controls in Q15, coefficients in Q31.
  static constexpr i32 one = 67108864;
  i32 grain[64];
  i32 line[2][256], pole[2], low[2], body[2], knob[8], target[8];
  i32 onset, phaseVelocity, flutter, distance, reference, envelope, gain, wet;
  i32 particle, position, velocity, bed, previous, scar, bearing;
  u32 wowPhase, capstan, phase, random, cursor, valid, repeat, model, started;
  static i32 mul(i32 x, i32 y) { return q31::multiply(x, y); }
  static i32 mag(i32 x) { return x < 0 ? -x : x; }
  static i32 max2(i32 a, i32 b) { return a > b ? a : b; }
  static i32 lerp(i32 x, i32 y, i32 w) { return x + mul(y - x, w); }
  static i32 out(i32 a) {
    return a >= one ? 2147483647 : a <= -one ? -2147483647 : a * 32;
  }
  u32 roll() {
    u32 r = random;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    return random = r;
  }
  // Smooth parabolic oscillator with a continuous first derivative.
  static i32 wave(u32 angle) {
    const i32 x = static_cast<i32>(angle >> 16) - 32768;
    return (x * (32768 - mag(x))) >> 13;
  }
  void reset() {
    // No delay-line clear on the audio thread. valid gates every tap.
    for (u32 c = 0; c < 2; c++)
      pole[c] = low[c] = body[c] = 0;
    for (u32 j = 0; j < 8; j++)
      knob[j] = target[j] = 0;
    onset = phaseVelocity = flutter = distance = reference = envelope = wet = 0;
    particle = position = velocity = bed = previous = scar = bearing = 0;
    wowPhase = capstan = phase = cursor = valid = repeat = started = 0;
    random = 0xb6ccd35u;
    model = 2;
    gain = one;
  }
  void prepare(Parameters p) {
    for (u32 i = 0; i < 8; i++)
      target[i] = p[i] < 0 ? 0 : p[i] >> 16;
  }
  void process(i32 *l, i32 *r) {
    const u32 wanted = target[0] < 10923 ? 2 : target[0] < 21846 ? 0 : 1;
    if (!wet) {
      if (model != wanted) {
        particle = position = velocity = bed = bearing = previous = 0;
      }
      model = wanted;
      repeat = 0;
      distance = 0;
    }
    if (model == 2 && !wet) {
      // No audio work while the independent insert is bypassed.
      started = valid = cursor = 0;
      reference = envelope = velocity = position = particle = bed = previous =
          bearing = 0;
      onset = 0;
      gain = one;
      pole[0] = pole[1] = low[0] = low[1] = body[0] = body[1] = 0;
      return;
    }
    for (u32 i = 1; i < 8; i++) {
      const i32 diff = target[i] - knob[i];
      knob[i] += started && mag(diff) > 12 ? diff / 12 : diff;
    }
    started = 1;
    const bool tape = model == 1;
    const i32 heat = knob[1], motion = knob[2], dust = knob[3], tone = knob[4],
              press = knob[5], pops = knob[6], noise = knob[7];
    i32 peak = 0;
    i32 sum = 0;
    for (u32 i = 0; i < 64; i++) {
      sum += (l[i] >> 8) + (r[i] >> 8);
      line[0][cursor + i] = l[i] >> 5;
      line[1][cursor + i] = r[i] >> 5;
      peak = max2(peak, max2(mag(l[i] >> 5), mag(r[i] >> 5)));
    }
    reference = max2(peak, reference - (reference + 511) / 512);
    // Common speed for both channels. A record turns once per 1.8 s.
    phase += tape ? 5240000u : 3462847u;
    wowPhase += 19570000u;
    capstan += 48300000u;
    phaseVelocity +=
        ((static_cast<i32>(roll() >> 16) - 32768) - phaseVelocity) / 22;
    flutter += (phaseVelocity - flutter) / 9;
    // Shared moving read head. The reel, pinch roller and capstan have
    // different periods. Drift gently detunes the roller, never the stereo
    // pair.
    const i32 roller = wave(wowPhase + static_cast<u32>(flutter) * 24000u);
    const i32 excursion =
        tape ? 39 * wave(phase) + 10 * roller + 2 * wave(capstan) + 7 * flutter
             : 17 * wave(phase) + roller + 2 * flutter;
    // Brief loss of tension. The read head falls behind, then catches
    // up more gradually. Limit travel even at maximum wow and stretch.
    if (tape) {
      if ((roll() >> 16) < static_cast<u32>(pops >> 7))
        particle = pops;
      particle -= (particle + 31) >> 5;
      position += (particle - position) / 6;
    }
    const i32 goal = 64 * 65536 + mul(excursion, motion * 65535) * 2 +
                     (tape ? position * 18 : 0);
    if (!distance)
      distance = goal;
    const i32 delta = (goal - distance) / 64;
    // A block average picks out sustained low notes. Link the stereo peak
    // with this bass detector so the kick pulls the whole bed down together.
    const i32 bassPeak = (mag(sum) >> 4) + (mag(sum) >> 6);
    peak = max2(peak, bassPeak);
    // Use the previous envelope for the delayed audio block. This lets
    // the leading edge of a hit through before compression pulls it down.
    // The release slows as the detector approaches the body of the loop.
    // Press lengthens that tail.
    // Align the linked transient detector with the delayed block. Only
    // restore attacks above the noise floor, leaving rests and hiss alone.
    const i32 control = envelope;
    const i32 hit = onset;
    const i32 rise = max2(0, peak - envelope);
    onset = static_cast<i32>((static_cast<u32>(rise >> 10) * 32768u) /
                             (2048u + static_cast<u32>(peak >> 10)));
    const i32 release = (tape ? 43200000 : 35200000) - press * 660;
    envelope = lerp(envelope, peak,
                    peak > envelope
                        ? 1320000000
                        : (envelope > reference / 2 ? release * 2 : release));
    // Gain = (1 + k * 0.12) / (1 + k * envelope), k = 42*Press^2.
    // The Q10 detector and Q9 slope leave room for full-scale stereo.
    const i32 slope = (press * press) / 50000;
    const i32 level = 524288 + slope * (control >> 16);
    const i32 ratio = static_cast<i32>((524288u + slope * 123u) * 1024u /
                                       static_cast<u32>(level));
    i32 makeup = ratio * 65536;
    if (tape)
      makeup -= mul(makeup, position * 24000);
    // The surface breathes less than the music. Silence eventually clears
    // the floor, without gating it between hits.
    const i32 surface = mul(reference * 4, one * 5 + makeup * 3);
    // Slow changes in the groove bed follow the platter, independent of Dust.
    const i32 bedLevel = tape ? 5500 : 6200 + (wave(phase) >> 4);
    const i32 floor = mul(surface, noise * bedLevel);
    // Drive into a bounded cubic, then compensate before linked gain.
    // Crossfade toward a 2:1 sample hold only in the last fifth of Warmth.
    const i32 grit = max2(0, heat - 26214) * 52000;
    const i32 drive = 134217728 + heat * (tape ? 20500 : 16384);
    makeup = static_cast<i32>((static_cast<u32>(makeup) / 256 * 1024u) /
                              (1024u + static_cast<u32>(heat) / 11)) *
             256;
    // Press adds up to 3 dB of attack. Cap the boost on quiet material
    // to keep the gain ramp and the final Q31 multiply in range.
    const i32 punch = ((hit * press) >> 15) * 27000;
    makeup += mul(makeup > one * 2 ? one * 2 : makeup, punch);
    const i32 gainStep = (makeup - gain) / 64;
    const i32 lp =
        tape ? max2(180000000, 2020000000 - tone * 30000 - dust * 12000 -
                                   position * 14500 - envelope * 3)
             : 2100000000 - tone * 30000;
    // Tilt the existing low shelf down as Press rises. The sub band
    // stays controlled while the initial pick and snare crack cut through.
    const i32 warmth = heat * (tape ? 31000 : 15200);
    const i32 warm = warmth - mul(warmth + 470000000, press * 39000);

    const i32 nextWet = wanted == model
                            ? max2(0, wet < 32128 ? wet + 640 : 32768)
                            : max2(0, wet - 4096);
    const i32 wetStep = (nextWet - wet) * 1023;
    i32 mix = wet * 65535;
    // Fine dust is sparse. A deeper groove defect has a minimum
    // impact and can return once, quieter, one turn later at 33 1/3 rpm.
    const u32 event = roll();
    const u32 when = event >> 26;
    if (!tape) {
      const u32 shape = roll();
      const i32 size = static_cast<i32>(shape >> 17);
      const bool pop = (shape & 65535) < static_cast<u32>(pops >> 6);
      const i32 amount = pop ? 670000000 + pops * 42000
                         : (event & 65535) < static_cast<u32>(dust >> 4)
                             ? dust * 26500
                             : 0;
      const i32 strength = pop ? 1280000000 + size * 26000 : size * 65535;
      const i32 bump = mul(mul(surface, amount), strength);
      i32 tick = event & 0x80000000u ? -bump : bump;
      if (repeat && !--repeat && pops)
        tick += mul(surface, scar);
      if (pop && !repeat && (event & 0x10000)) {
        scar = (tick < 0 ? -amount : amount) / 3;
        repeat = 1240;
      }
      const i32 rate =
          (pop ? 355000000 : 760000000) + static_cast<i32>(roll() >> 4);
      i32 a = particle, b = position, c = velocity;
      for (u32 i = 0; i < 64; ++i) {
        if (i == when)
          a += tick;
        a -= a / 4;
        b += mul(a - b, rate);
        c += mul(b - c, 95000000);
        grain[i] = b - c;
      }
      particle = a;
      position = b;
      velocity = c;
    }
    // A soft low-mid bed under vinyl ticks. High-pass the tape bed to
    // remove rumble, then round the top of the hiss with a second pole.
    i32 hiss = bed, slow = bearing, filtered = previous;
    const i32 rate = tape ? 1280000000 : 600000000;
    const i32 base = tape ? 320000000 : 31000000;
    for (u32 i = 0; i < 64; ++i) {
      const i32 white = static_cast<i32>(roll() >> 1) - 1073741824;
      hiss += mul(white - hiss, rate);
      filtered += mul(hiss - filtered, rate);
      slow += mul(filtered - slow, base);
      grain[i] = tape ? mul(filtered - slow, floor)
                      : grain[i] + mul(filtered / 3 + slow, floor);
    }
    bed = hiss;
    bearing = slow;
    previous = filtered;
    const i32 bodyRate = tape ? 60000000 : 75000000;
    for (u32 ch = 0; ch < 2; ch++) {
      i32 *dst = ch ? r : l;
      const i32 first = dst[0];
      const i32 *samples = line[ch];
      i32 head = distance;
      for (u32 i = 0; i < 64; i++) {
        const u32 age = static_cast<u32>(head) >> 16;
        const u32 j = (cursor + i - age) & 255;
        // A three-point interpolator keeps the top end more stable
        // through a sweep than a linear crossfade between adjacent taps.
        if (valid + i <= age + 1) {
          dst[i] = samples[cursor + i];
          head += delta;
          continue;
        }
        const i32 t = (head & 65535) * 32768;
        const i32 center = samples[j];
        const i32 older = samples[(j - 1) & 255];
        const i32 newer = samples[(j + 1) & 255];
        const i32 bend = mul(t, 2147483647 - t);
        dst[i] =
            lerp(center, older, t) + mul(center * 2 - older - newer, bend) / 2;
        head += delta;
      }
      i32 mid = pole[ch], lo = low[ch], bass = body[ch];
      for (u32 i = 0; i < 64; i++) {
        mid += mul(dst[i] - mid, lp);
        lo += mul(mid - lo, lp);
        bass += mul(lo - bass, bodyRate);
        dst[i] = mul((lo + mul(bass, warm)) * 8, drive) * 2;
      }
      pole[ch] = mid;
      low[ch] = lo;
      body[ch] = bass;
      if (grit) {
        for (u32 i = 1; i < 64; i += 2)
          dst[i] = lerp(dst[i], dst[i - 1], grit);
      }
      i32 blend = mix, amp = gain;
      for (u32 i = 0; i < 64; i++) {
        const i32 raw = samples[cursor + i];
        const i32 shaped = max2(-one, dst[i] > one ? one : dst[i]);
        const i32 cube = mul(shaped * 16, mul(shaped * 16, shaped * 16));
        const i32 soft = shaped - mul(cube, 178956971);
        const i32 color = mul(soft * 8, amp * 4);
        dst[i] = blend ? out(lerp(raw, color + grain[i], blend)) : first;
        amp += gainStep;
        blend += wetStep;
      }
    }
    wet = nextWet;
    distance = goal;
    gain = makeup;
    cursor = (cursor + 64) & 255;
    valid = valid < 256 ? valid + 64 : 256;
  }
};
} // namespace master_vibe
} // namespace extensions
} // namespace opxy
