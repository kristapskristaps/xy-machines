#include <opxy/extension/Extension.hpp>
#include <opxy/extension/LiveInput.hpp>
#include "dynamics.hpp"
#include "tuner.hpp"
#include "keys.hpp"

namespace opxy { namespace extensions { namespace autotune {
namespace {
Keyboard keyboard;
void activity(const InputActivity& event) { keyboard.note(event); }
u32 keyboard_options(const u32* c, u32 scale) {
    // Idle Keys restores the selected lead, including manual scales and Lift.
    const u32 fallback = c[0] == 1 ? scale : 25 + c[0];
    return keyboard.encode(fallback) | (c[1] << 10) | (c[2] << 11) |
        (c[4] << 15) | (c[5] << 18) | (c[6] << 19);
}
constexpr live_input::Performance keys = {3, 1, keyboard_options};
Tuner tuner;
Dynamics dynamics;
constexpr const char* scales[] = {
    "off", "brain", "chromatic",
    "C major", "C# major", "D major", "Eb major", "E major", "F major",
    "F# major", "G major", "Ab major", "A major", "Bb major", "B major",
    "C minor", "C# minor", "D minor", "Eb minor", "E minor", "F minor",
    "F# minor", "G minor", "G# minor", "A minor", "Bb minor", "B minor",
    "lift +3", "lift +5", "lift +7",
};
constexpr const char* speeds[] = {"smooth", "hard"};
constexpr const char* harmonies[] = {
    "off", "keys", "stack", "wide", "double", "third up", "third down", "thirds", "triad", "octaves", "choir",
};
constexpr const char* blend[] = {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%"};
constexpr const char* dynamics_modes[] = {"off", "soft"};
}
extern constexpr Hooks hooks = Hooks().with_input_activity(activity);
constexpr const char* amounts[] = {"0%", "13%", "27%", "40%", "53%", "67%", "80%", "100%"};
constexpr u32 strength[] = {0, 2, 4, 6, 8, 10, 12, 15};
constexpr u32 voices[] = {0, 0, 8, 9, 3, 1, 2, 4, 5, 6, 7};
extern constexpr live_input::Controls input_controls = {
    {
        {"tune", scales, sizeof(scales) / sizeof(*scales), 0},
        {"speed", speeds, 2, 0},
        {"amount", amounts, sizeof(amounts) / sizeof(*amounts), 7},
        {"harmony", harmonies, 11, 0},
        {"mix", blend, 8, 4},
        {"compress", dynamics_modes, 2, 0},
        {"de-ess", dynamics_modes, 2, 0},
    },
    "m1 > lead", "m1 > harmony", &keys,
};

struct VocalChoices { u32 values[4]; };

void prepare_input(u32 mode, u32 retune, u32 amount, u32 automatic_mask,
                   const VocalChoices& extra = {}) {
    tuner.prepare(mode, retune, amount, automatic_mask, extra.values[0], extra.values[1]);
    dynamics.prepare(extra.values[2] != 0, extra.values[3] != 0);
}

void prepare_input(const live_input::Parameters& parameters) {
    const u32* values = parameters.choices;
    if (values[3] == 1) {
        const u32 word = parameters.performance;
        const u32 code = word & 1023u;
        u32 count;
        const u32 mask = Keyboard::decode(code, count);
        const u32 first = Keyboard::start(5) + 25;
        const u32 idle = code >= first && code < first + 30 ? code - first : 1;
        prepare_input(count ? 31 + count : idle, (word >> 10) & 1, strength[(word >> 11) & 7], mask,
                      {{0, (word >> 15) & 7, (word >> 18) & 1, (word >> 19) & 1}});
        return;
    }
    prepare_input(values[0], values[1], strength[values[2]], parameters.brain,
                  {{voices[values[3]], values[4], values[5], values[6]}});
}

void reset_input() {
    tuner.reset();
    dynamics.reset();
}

void process_input(i32* stereo) {
    tuner.process(stereo);
    dynamics.process(stereo);
}
}}}
