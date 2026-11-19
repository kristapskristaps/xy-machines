#include <opxy/extension.hpp>
#include <opxy/live_input.hpp>
#include "dynamics.hpp"
#include "tuner.hpp"

namespace opxy { namespace extensions { namespace autotune {
namespace {
Tuner tuner;
Dynamics dynamics;
constexpr const char* scales[] = {
    "off", "auto", "chromatic",
    "C major", "C# major", "D major", "Eb major", "E major", "F major",
    "F# major", "G major", "Ab major", "A major", "Bb major", "B major",
    "C minor", "C# minor", "D minor", "Eb minor", "E minor", "F minor",
    "F# minor", "G minor", "G# minor", "A minor", "Bb minor", "B minor",
};
constexpr const char* speeds[] = {"smooth", "hard"};
constexpr const char* harmonies[] = {
    "off", "third up", "third down", "double", "thirds", "triad", "octaves", "choir",
};
constexpr const char* blend[] = {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%"};
constexpr const char* dynamics_modes[] = {"off", "soft"};
}
extern constexpr Hooks hooks = Hooks();
constexpr const char* amounts[] = {"0%", "7%", "13%", "20%", "27%", "33%", "40%", "47%", "53%", "60%", "67%", "73%", "80%", "87%", "93%", "100%"};
extern constexpr live_input::Controls input_controls = {
    {
        {"tune", scales, sizeof(scales) / sizeof(*scales), 0},
        {"retune", speeds, 2, 0},
        {"amount", amounts, sizeof(amounts) / sizeof(*amounts), 15},
        {"harmony", harmonies, 8, 0},
        {"blend", blend, 8, 0},
        {"compress", dynamics_modes, 2, 0},
        {"de-ess", dynamics_modes, 2, 0},
    },
    "m1 > quick", "m1 > vocal fx",
};

struct VocalChoices { u32 values[4]; };

void prepare_input(u32 mode, u32 retune, u32 amount, u32 automatic_mask,
                   const VocalChoices& extra = {}) {
    tuner.prepare(mode, retune, amount, automatic_mask, extra.values[0], extra.values[1]);
    dynamics.prepare(extra.values[2] != 0, extra.values[3] != 0);
}

void prepare_input(const live_input::Parameters& parameters) {
    const u32* values = parameters.choices;
    prepare_input(values[0], values[1], values[2], parameters.brain,
                  {{values[3], values[4], values[5], values[6]}});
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
