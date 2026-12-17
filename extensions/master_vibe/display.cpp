#include "display.h"
namespace opxy {
namespace extensions {
namespace master_vibe {
void display_reset(DisplayState &s) {
  s.header.reset();
  s.clock = 0;
}
void display_parameter_reset(DisplayState &, u32) {}
void display(DisplayState &s, const draw::Input &in, Frame &f) {
  using namespace draw;
  i32 v[8];
  char values[8][header_capacity] = {};
  for (u32 i = 0; i < 8; ++i) {
    v[i] = clamp(in.slots[i] >> 16, 0, 32767);
    header_amount(values[i], header_capacity, in.slots[i]);
  }
  const bool tape = v[0] >= 21846;
  const bool off = v[0] < 10923;
  const char *titles[8] = {
      "mode", "warmth", tape ? "wobble" : "motion", tape ? "wear" : "dust",
      "tone", "press",  tape ? "catch" : "pops",    tape ? "hiss" : "noise"};
  copy(values[0], header_capacity, off ? "off" : tape ? "tape" : "vinyl");
  page_header(s.header, in, f, titles, values, 0);
  for (u32 i = 8; i < Frame::node_count; ++i)
    hide(f, i);
  if (!off && !in.reduced_motion)
    s.clock = (s.clock + clamp(in.elapsed, 0, 100)) % 18432;
  const i32 angle = in.reduced_motion ? 0 : s.clock * 2000 / 1024;
  const i32 wobble = sine(angle * 2) * v[2] / 32768;
  if (tape || off) {
    place(f, 13, 240 * unit, 134 * unit, unit, 0, keep);
    for (i32 i = 0; i < 2; ++i) {
      const i32 x = (182 + 116 * i) * unit;
      const i32 winding = sine(angle / 10) / 8;
      place(f, 14 + i, x, 126 * unit, 870 + (i ? winding : -winding), 0, keep);
      place(f, 16 + i, x, 126 * unit, unit, 0, keep);
      turn(f, 16 + i,
           rotation(-angle * 2 + (i ? 1 : -1) * sine(angle / 10) / 2 +
                    wobble / 10));
    }
    if (off)
      place(f, 19, 240 * unit, 126 * unit, unit, 0, keep);
    else
      place(f, 18, 240 * unit, (154 - v[5] / 2600) * unit + wobble * 3,
            710 + v[1] / 54, 0, keep);
  } else {
    const i32 x = 209 * unit + wobble * 3;
    place(f, 8, x, 131 * unit, unit, 0, keep);
    place(f, 9, x, 131 * unit, 660 + v[1] / 62, 0, keep);
    place(f, 10, x, 131 * unit, unit, 0, keep);
    turn(f, 9, rotation(angle));
    turn(f, 10, rotation(angle));
    if (v[3] || v[6]) {
      place(f, 20, x, 131 * unit, 540 + v[3] / 70 + v[6] / 340, 0, keep);
      turn(f, 20, rotation(angle));
    }
    place(f, 11, 315 * unit, 76 * unit, unit, 0, keep);
    place(f, 12, 315 * unit, 76 * unit, unit, 0, keep);
    turn(f, 12, rotation(24 + v[4] / 384 + wobble / 128));
  }
}
} // namespace master_vibe
} // namespace extensions
} // namespace opxy
