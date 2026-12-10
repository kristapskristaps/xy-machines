#include "../core.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    if (argc != 9) return 2;
    opxy::i32 parameters[8] = {};
    for (unsigned i = 0; i < 8; ++i) {
        char* end = nullptr;
        errno = 0;
        const long value = std::strtol(argv[i + 1], &end, 10);
        if (errno || end == argv[i + 1] || *end || value < 0 || value > 0x7fffffff) return 2;
        parameters[i] = static_cast<opxy::i32>(value);
    }
    static opxy::i32 scratch[afterlight::buffer_words];
    afterlight::State state;
    afterlight::initialize(state);
    opxy::i32 stereo[2 * opxy::block_frames];
    opxy::i32 left[opxy::block_frames], right[opxy::block_frames];
    while (const auto count = std::fread(stereo, sizeof(stereo[0]), 2 * opxy::block_frames, stdin)) {
        if (count != 2 * opxy::block_frames) return 2;
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            left[i] = stereo[2 * i];
            right[i] = stereo[2 * i + 1];
        }
        afterlight::process(state, {scratch, afterlight::buffer_words}, left, right, parameters);
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            stereo[2 * i] = left[i];
            stereo[2 * i + 1] = right[i];
        }
        if (std::fwrite(stereo, sizeof(stereo[0]), 2 * opxy::block_frames, stdout) != count) return 1;
    }
    return std::ferror(stdin) || std::fflush(stdout) != 0;
}
