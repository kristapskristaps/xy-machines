#pragma once
#include <opxy/effect.hpp>

namespace afterlight {
constexpr unsigned tank_frames = 2048;
constexpr unsigned diffuser_frames = 256;
constexpr unsigned return_frames = 2048;
constexpr unsigned buffer_words = 4 * tank_frames + 6 * diffuser_frames + 4 * return_frames;

struct State {
    opxy::u32 written;
    opxy::u32 position;
    opxy::u32 phase[4];
    opxy::i32 damper[4];
    opxy::i32 feedback[4];
    opxy::i32 bass[2];
    opxy::i32 decimator_history[2][2][6];
    opxy::i32 previous_wet[2];
    opxy::i32 delay[4];
    opxy::i32 tone;
    opxy::i32 drift;
    opxy::i32 bloom;
    opxy::i32 size;
    opxy::i32 predelay;
    opxy::i32 width;
    opxy::i32 bass_alpha;
    bool started;
};

void initialize(State& state);
void process(State& state, opxy::Buffer buffer, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters);
}
