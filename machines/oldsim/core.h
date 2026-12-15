#pragma once
#include <opxy/effect.hpp>

namespace oldsim {
// 1500-frame maximum delay + two cubic taps + 64-frame writer lead fits here.
const opxy::u32 line_frames = 2048;
const opxy::u32 line_words = line_frames + 4;
const opxy::u32 buffer_words = 2 * line_words;
struct State {
    opxy::u32 write, written, ready, random, noise_random, wait, event, duration, kind;
    opxy::i32 controls[7], wow[2][2], flutter[2][2];
    opxy::i32 delay[2], gate[2], drive, makeup, amount, hiss;
    opxy::i32 hp, lp, bump, gain;
    opxy::i32 dc[2], low[2][2], bass[2], record[2][2];
    opxy::i32 event_scale;
    opxy::u32 platter, dust_seed;
    opxy::i32 grit, envelope, reference, surface, tape_lp, vinyl;
    opxy::i32 groove[2], rumble[2], tape_air[2], tape_base[2];
    opxy::i32 fleck[2], air_tone, recent_peak;
    opxy::u32 fleck_frame, cursor, stride;
    bool heavy;
};
void initialize(State &state);
void process(State &state, opxy::Buffer buffer, opxy::Channel left, opxy::Channel right,
             opxy::Parameters parameters);
} // namespace oldsim
