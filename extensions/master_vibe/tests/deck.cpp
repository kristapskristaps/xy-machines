#include "display.cpp"
#include "extension.cpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace opxy;
using namespace opxy::extensions::master_vibe;
static void check(bool ok, const char *why) {
  if (!ok) {
    std::puts(why);
    std::exit(1);
  }
}
int main() {
  i32 p[8] = {}, l[64], r[64];
  for (u32 m = 0; m < 3; m++) {
    processor.reset();
    for (auto &x : p)
      x = 2147483647;
    p[0] = m == 2 ? 0 : (m ? 2147483647 : 1073741824);
    processor.prepare(p);
    DisplayState s = {};
    display_reset(s);
    for (unsigned j = 0; j < 2; j++) {
      draw::Input in = {};
      Frame frame = {};
      for (int q = 0; q < 8; q++)
        in.slots[q] = p[q];
      for (int q = 0; q < 4; q++)
        in.shown[q] = j * 4 + q;
      display(s, in, frame);
      check(draw::valid(frame), "bad display");
    }
    double energy = 0;
    for (int b = 0; b < 6000; b++) {
      for (int i = 0; i < 64; i++) {
        l[i] = b < 64    ? 0
               : b < 500 ? (i % 2 ? -2147483647 - 1 : 2147483647)
                         : int(2e8 * sin((64 * b + i) * .04));
        r[i] = l[i] / 2;
      }
      const i32 dry = l[0];
      processor.process(l, r);
      if (b < 64)
        for (int i = 0; i < 64; i++)
          check(!l[i] && !r[i], "stale audio");
      if (m == 2)
        check(l[0] == dry, "off is not transparent");
      if (b >= 500)
        energy += double(l[0]) * l[0];
    }
    check(energy > 1e16, "silent");
  }
  // Measure gain on a loud hit and recovery over a quieter tail.
  for (int m = 0; m < 2; ++m) {
    Deck d = {};
    d.reset();
    i32 params[8] = {m ? 2147483647 : 1073741824, 0, 0, 0, 0, 2040109465, 0, 0};
    d.prepare(params);
    i32 hit = 0, attack = 0;
    for (int b = 0; b < 320; ++b) {
      for (int i = 0; i < 64; ++i)
        l[i] = r[i] = b == 100 ? 900000000 : 30000000;
      d.process(l, r);
      if (b == 200)
        check(d.gain > hit && d.gain < hit * 4, "Gradual release");
      if (b == 101)
        attack = d.gain;
      if (b == 102) {
        hit = d.gain;
        check(attack > hit + hit / 4 && attack < hit * 2,
              "Restore the onset before the quieter compressed tail");
      }
    }
    check(hit > 0 && hit < Deck::one / 2 && d.gain > hit * 3,
          "Press should duck both channels and recover");
    params[0] = 0;
    d.prepare(params);
    for (int b = 0; b < 12; ++b) {
      for (int i = 0; i < 64; ++i) {
        l[i] = 1234567 + i;
        r[i] = -8765432 + i;
      }
      d.process(l, r);
    }
    for (int i = 0; i < 64; ++i)
      check(l[i] == 1234567 + i && r[i] == -8765432 + i,
            "Bypass must be bit-transparent after fade");
  }
  // Isolate texture from the audio on a steady input. The noise control
  // must not change the read head timing, even when the controls move.
  for (int model = 0; model < 2; ++model) {
    Deck clean = {}, noisy = {};
    clean.reset();
    noisy.reset();
    i32 params[8] = {model ? 2147483647 : 1073741824,
                     1181116006,
                     665719930,
                     0,
                     1116691496,
                     1675037245,
                     0,
                     0};
    clean.prepare(params);
    params[7] = 536870912;
    noisy.prepare(params);
    double energy = 0, change = 0;
    i32 prior = 0;
    for (int b = 0; b < 1400; ++b) {
      i32 cl[64], cr[64];
      for (int i = 0; i < 64; i++)
        cl[i] = cr[i] = l[i] = r[i] = 400000000;
      clean.process(cl, cr);
      noisy.process(l, r);
      check(clean.distance == noisy.distance, "Noise must preserve stereo wow");
      if (b < 200)
        continue;
      for (int i = 0; i < 64; i++) {
        const i32 diff = l[i] - cl[i];
        energy += double(diff) * diff;
        change += double(diff - prior) * (diff - prior);
        prior = diff;
      }
    }
    check(energy > 1e11 && change < energy,
          "Texture must be audible and band-limited");
  }
  // Count isolated contacts over roughly 30 seconds. Strong defects
  // should stay separate from the finer, more frequent dust layer.
  for (int layer = 0; layer < 2; layer++) {
    Deck record = {};
    record.reset();
    i32 params[8] = {1073741824, 0, 0, 0, 0, 0, 0, 0};
    params[layer ? 6 : 3] = layer ? 579820585 : 730144440;
    record.prepare(params);
    int last = -10, contacts = 0, loud = 0;
    for (int b = 0; b < 20672; ++b) {
      for (int i = 0; i < 64; i++)
        l[i] = r[i] = 429496729;
      record.process(l, r);
      i32 peak = 0;
      for (auto value : record.grain)
        peak = Deck::max2(peak, Deck::mag(value));
      if (peak > 4096) {
        if (b - last > 3)
          ++contacts;
        last = b;
      }
      if (peak > 810000)
        ++loud;
    }
    check(layer ? contacts > 15 && contacts < 95 && loud > 10
                : contacts > 110 && contacts < 330 && loud == 0,
          "Vinyl contact spacing and level");
  }
  DisplayState screen = {};
  display_reset(screen);
  draw::Input in = {};
  Frame f = {};
  in.elapsed = 32;
  in.slots[0] = 2147483647;
  for (int i = 0; i < 4; i++)
    in.shown[i] = i;
  display(screen, in, f);
  const i32 hub = f.nodes[16].sin;
  display(screen, in, f);
  check(hub != f.nodes[16].sin && draw::valid(f), "Reel must turn");
  for (int i = 0; i < 4; i++)
    in.shown[i] = i + 4;
  in.reduced_motion = 1;
  display(screen, in, f);
  check(screen.header.page == 1 && f.nodes[16].sin == 0,
        "Page and reduced motion");
  for (const auto &text : f.texts)
    check(text.chars[0], "Missing header value");
  Deck tape = {};
  tape.reset();
  i32 test[8] = {2147483647, 0, 1073741824};
  tape.prepare(test);
  i32 minDelay = 64 * 65536, maxDelay = minDelay;
  for (int b = 0; b < 1800; b++) {
    for (int i = 0; i < 64; i++)
      l[i] = r[i] = 1000000;
    tape.process(l, r);
    if (tape.distance < minDelay)
      minDelay = tape.distance;
    if (tape.distance > maxDelay)
      maxDelay = tape.distance;
    check(tape.distance > 2 * 65536 && tape.distance < 125 * 65536,
          "Delay bounds");
    for (int i = 0; i < 64; i++)
      check(l[i] == r[i], "Stereo pitch coherence");
  }
  check(maxDelay - minDelay > 30 * 65536, "Tape wobble depth");
  return 0;
}
