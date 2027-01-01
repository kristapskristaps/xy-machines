#pragma once
#include <opxy/extension/Extension.hpp>

namespace opxy { namespace extensions { namespace autotune {
struct Keyboard {
    u16 tracks[128];
    u16 counts[12];

    void note(const InputActivity& event) {
        if (event.pitch >= 128 || event.track >= 16) return;
        const u32 bit = 1u << event.track;
        auto& held = tracks[event.pitch];
        if (bool(held & bit) == event.pressed) return;
        held ^= bit;
        auto& count = counts[event.pitch % 12];
        if (event.pressed) ++count;
        else --count;
    }

    // Rank sorted subsets by size and combinatorial number system.
    // 12 + 66 + 220 + 495 chords leave room for every idle Brain code.
    static u32 choose(u32 n, u32 k) {
        static constexpr u16 table[][5] = {
            {1, 0, 0, 0, 0},
            {1, 1, 0, 0, 0},
            {1, 2, 1, 0, 0},
            {1, 3, 3, 1, 0},
            {1, 4, 6, 4, 1},
            {1, 5, 10, 10, 5},
            {1, 6, 15, 20, 15},
            {1, 7, 21, 35, 35},
            {1, 8, 28, 56, 70},
            {1, 9, 36, 84, 126},
            {1, 10, 45, 120, 210},
            {1, 11, 55, 165, 330},
        };
        return table[n][k];
    }
    static u32 start(u32 n) {
        static constexpr u16 offsets[] = {0, 1, 13, 79, 299, 794};
        return offsets[n];
    }
    u32 encode(u32 scale) const {
        u32 n = 0, rank = 0;
        for (u32 p = 0; p < 12 && n < 4; ++p)
            if (counts[p]) rank += choose(p, ++n);
        return n ? start(n) + rank : start(5) + scale;
    }
    static u32 decode(u32 code, u32& count) {
        count = 0;
        if (!code || code >= start(5)) {
            if (code <= start(5) || code > start(5) + 24) return 0;
            const u32 index = code - start(5) - 1;
            const u32 root = index % 12, intervals = index >= 12 ? 0xb35u : 0xab5u;
            return ((intervals << root) | (intervals >> (12 - root))) & 0xfffu;
        }
        while (code >= start(count + 1)) ++count;
        u32 rank = code - start(count), mask = 0, k = count;
        for (u32 p = 12; p && k;) {
            const u32 value = choose(--p, k);
            if (value > rank) continue;
            mask |= 1u << p;
            rank -= value;
            --k;
        }
        return mask;
    }
};
}}}
