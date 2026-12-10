#pragma once
#include <opxy/effect.hpp>

namespace afterlight {
constexpr unsigned buffer_words = 4 * 4096 + 2 * (3 * 1024 + 8192);

struct State {
    opxy::u32 written;
    opxy::u32 position;
    opxy::u32 phase[4];
    opxy::i32 damper[4];
    opxy::i32 feedback[4];
    opxy::i32 bass[2];
    opxy::i32 tone;
    opxy::i32 drift;
    opxy::i32 bloom;
    bool started;
};

void initialize(State& state);
void process(State& state, opxy::Buffer buffer, opxy::Channel left,
             opxy::Channel right, opxy::Parameters parameters);
}
