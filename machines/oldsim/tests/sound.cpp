#include "../fx.cpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static const double pi = 3.14159265358979323846;
static void require(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
static int control(double x) { return static_cast<int>(x * 2147483647); }
struct Fixture {
    oldsim::State state;
    std::vector<int> memory;
    int p[8], left[64], right[64];
    Fixture() : memory(oldsim::buffer_words, 0x60000000), p{} { oldsim::initialize(state); }
    void run() { oldsim::process(state, {memory.data(), oldsim::buffer_words}, left, right, p); }
    void zero() {
        for (unsigned i = 0; i < 64; ++i)
            left[i] = right[i] = 0;
    }
};
static double rms(double frequency, unsigned model, double saturation = 0) {
    Fixture f;
    f.p[4] = control((model + .5) / 4);
    f.p[2] = control(saturation);
    double energy = 0;
    for (unsigned b = 0; b < 300; ++b) {
        for (unsigned i = 0; i < 64; ++i)
            f.left[i] = f.right[i] = control(.18 * std::sin(2 * pi * frequency * (b * 64 + i) / 44100));
        f.run();
        if (b > 100)
            for (unsigned i = 0; i < 64; ++i) {
                double x = f.left[i] / 2147483648.;
                energy += x * x;
            }
    }
    return std::sqrt(energy / (199 * 64));
}
// Compare the third harmonic to the fundamental at two settled settings.
static double third(unsigned model, double drive, double squeeze) {
    Fixture f;
    f.p[4] = control((model + .5) / 4);
    f.p[2] = control(drive);
    f.p[5] = control(squeeze);
    double c = 0, s = 0, c3 = 0, s3 = 0;
    for (unsigned b = 0; b < 640; ++b) {
        for (unsigned i = 0; i < 64; ++i)
            f.left[i] = f.right[i] = control(.25 * std::sin(2 * pi * (i + b * 64) / 100));
        f.run();
        if (b < 240) continue;
        for (unsigned i = 0; i < 64; ++i) {
            double phase = 2 * pi * (i + b * 64) / 100;
            double x = f.left[i] / 2147483648.;
            c += x * std::cos(phase);
            s += x * std::sin(phase);
            c3 += x * std::cos(3 * phase);
            s3 += x * std::sin(3 * phase);
        }
    }
    require(c*c + s*s > 1, "tone was silent");
    return std::sqrt((c3*c3 + s3*s3) / (c*c + s*s));
}

int main() {
    for (unsigned model : {1u, 2u}) {
        require(third(model, .3, .2) < .01, "low drive should be gentle");
        require(third(model, .96, .93) > .10, "high drive and squeeze should add grit");
    }
    require(sizeof(oldsim::State) <= opxy::effect_buffered_state_bytes, "state exceeds native slot");
    Fixture flat;
    double sum = 0;
    unsigned peak_frame = 0;
    double peak = 0;
    for (unsigned b = 0; b < 48; ++b) {
        flat.zero();
        if (!b)
            flat.left[0] = control(.25);
        flat.run();
        for (unsigned i = 0; i < 64; ++i) {
            require(flat.right[i] == 0, "stereo crosstalk with Spread off");
            if (b * 64 + i < 512)
                require(flat.left[i] == 0, "stale scratch or unprocessed dry leaked");
            const double x = flat.left[i] / 2147483648.;
            sum += x;
            if (std::fabs(x) > peak) {
                peak = std::fabs(x);
                peak_frame = b * 64 + i;
            }
        }
    }
    require(peak_frame == 512, "flat mode group delay changed");
    require(std::fabs(sum - .25) < .0001, "flat mode DC gain is not unity");
    oldsim::initialize(flat.state);
    for (unsigned b = 0; b < 80; ++b) {
        flat.zero();
        flat.run();
        for (int x : flat.left)
            require(x == 0, "reset exposed old scratch");
    }
    for (opxy::Buffer absent : {opxy::Buffer{nullptr, 0}, opxy::Buffer{flat.memory.data(), 1}}) {
        std::fill(flat.left, flat.left + 64, 123);
        std::fill(flat.right, flat.right + 64, 123);
        oldsim::process(flat.state, absent, flat.left, flat.right, flat.p);
        for (unsigned i = 0; i < 64; ++i)
            require(!flat.left[i] && !flat.right[i], "missing buffer not silent");
    }
    const double mid = rms(1000, 0), high = rms(16000, 0);
    require(high > mid * .90, "clean path loses excessive high frequencies");
    require(rms(8000, 3) < rms(8000, 0) * .55, "dub lacks bandwidth reduction");
    require(rms(80, 3) < rms(80, 0) * .99, "dub lacks low cut");
    require(rms(1000, 1) > .08, "vinyl output unexpectedly quiet");
    Fixture linked, wide, dry0, dry1;
    for (Fixture *f : {&linked, &wide, &dry0, &dry1}) {
        f->p[0] = control(.8);
        f->p[1] = control(.7);
        f->p[2] = control(.6);
        f->p[3] = control(.8);
    }
    wide.p[5] = control(1);
    dry1.p[7] = control(1);
    double difference = 0;
    for (unsigned b = 0; b < 1600; ++b) {
        for (unsigned i = 0; i < 64; ++i) {
            const int x = control(.25 * std::sin(2 * pi * 440 * (b * 64 + i) / 44100));
            for (Fixture *f : {&linked, &wide, &dry0, &dry1})
                f->left[i] = f->right[i] = x;
        }
        for (Fixture *f : {&linked, &wide, &dry0, &dry1})
            f->run();
        for (unsigned i = 0; i < 64; ++i) {
            require(linked.left[i] == linked.right[i], "linked stereo wandered apart");
            require(!dry1.left[i] && !dry1.right[i], "Dry 100 must remove the processed return");
            difference += std::fabs((wide.left[i] - static_cast<double>(linked.left[i])) / 2147483648.);
        }
    }
    require(difference > 100, "Squeeze did not affect level");
    // The native source mixer adds d*source at full send. The wet return must
    // therefore scale by (1-d), including hiss, so Dry never doubles the signal.
    for (double dry : {0.0, .25, .5, .75, 1.0}) {
        Fixture f;
        f.p[7] = control(dry);
        double energy = 0;
        unsigned count = 0;
        for (unsigned b = 0; b < 600; ++b) {
            for (unsigned i = 0; i < 64; ++i)
                f.left[i] = f.right[i] = control(.18);
            f.run();
            if (b > 200)
                for (unsigned i = 0; i < 64; ++i) {
                    const double complete = f.left[i] / 2147483648. + .18 * dry;
                    require(std::fabs(complete - .18) < .00002,
                            "Dry crossfade changes settled correlated level");
                    energy += complete * complete;
                    ++count;
                }
        }
        require(std::fabs(std::sqrt(energy / count) - .18) < .00002, "Dry introduces an additive gain boost");
    }
    Fixture noise_off, noise_on, noise_dry;
    for (Fixture *f : {&noise_off, &noise_on, &noise_dry}) {
        f->p[0] = control(.7);
        f->p[1] = control(.5);
        f->p[3] = control(.8);
        f->p[5] = control(.6);
    }
    noise_on.p[6] = noise_dry.p[6] = control(1);
    noise_dry.p[7] = control(1);
    for (unsigned b = 0; b < 1000; ++b) {
        for (Fixture *f : {&noise_off, &noise_on, &noise_dry}) {
            f->zero();
            f->run();
        }
        require(noise_off.state.random == noise_on.state.random &&
                    noise_off.state.delay[0] == noise_on.state.delay[0],
                "Noise changed transport movement or event timing");
        for (int x : noise_dry.left)
            require(x == 0, "Dry 100 leaves hiss in the return");
    }
    for (double model : {.375, .625}) {
        for (double level : {.0005, .004, .03, .25}) {
            Fixture music, textured;
            music.p[4] = textured.p[4] = control(model);
            textured.p[6] = control(1);
            double clean = 0, bed = 0, loudest = 0;
            for (unsigned b = 0; b < 2400; ++b) {
                for (unsigned i = 0; i < 64; ++i) {
                    const int x = control(level * std::sin((64*b+i)*440*2*pi/44100));
                    music.left[i] = textured.left[i] = music.right[i] = textured.right[i] = x;
                }
                music.run(); textured.run();
                if (b < 200) continue;
                for (unsigned i = 0; i < 64; ++i) {
                    const double x = music.left[i], diff = textured.left[i] - x;
                    clean += x*x;
                    bed += diff*diff;
                    loudest = std::max(loudest, std::fabs(diff));
                }
            }
            const double ratio = std::sqrt(bed / clean);
            std::printf("model %.3f level %.4f texture %.1f dB\n", model, level, 20*std::log10(ratio));
            require(ratio > .00025 && ratio < .006, "texture follows the send");
            if (model == .375)
                require(loudest > control(level)*.035 && loudest < control(level)*.10,
                        "vinyl transients audible but limited at full Noise");
            else
                require(loudest < control(level)*.04, "no record pops on tape");
            for (unsigned b = 0; b < 2400; ++b) { textured.zero(); textured.run(); }
            for (int x : textured.left) require(std::abs(x) < 128, "surface fades on silence");
        }
    }
    // Detect sparse audible peaks at the normal listening setting without
    // accepting a louder steady bed as a substitute for crackle.
    for (double level : {.0005, .15}) {
        Fixture vinyl, base;
        vinyl.p[4] = base.p[4] = control(.375);
        vinyl.p[6] = control(.60);
        int events = 0, cooldown = 0;
        double floor = 0, high = 0;
        unsigned n = 0;
        for (unsigned b = 0; b < 6000; ++b) {
            for (unsigned i = 0; i < 64; ++i) {
                const int x = control(level * std::sin((64*b+i)*440*2*pi/44100));
                base.left[i] = base.right[i] = vinyl.left[i] = vinyl.right[i] = x;
            }
            vinyl.run(); base.run();
            if (b < 500) continue;
            for (unsigned i = 0; i < 64; ++i) {
                const double x = std::fabs(vinyl.left[i] - double(base.left[i])) / control(level);
                high = std::max(high, x);
                if (x > .009 && !cooldown) { ++events; cooldown = 256; }
                if (cooldown) --cooldown;
                if (vinyl.state.fleck_frame == 64 && !vinyl.state.stride && !cooldown) {
                    floor += x*x;
                    ++n;
                }
            }
        }
        require(events > 15 && events < 110, "vinyl grain count at 60 percent");
        require(high > .025 && high < .06, "vinyl pop level at 60 percent");
        require(n > 300000 && std::sqrt(floor/n) < .0005, "quiet continuous surface");
    }
    // Check deterministic event statistics over 24 seconds of groove.
    oldsim::State surface;
    oldsim::initialize(surface);
    surface.vinyl = control(1);
    unsigned small = 0, pops = 0, grouped = 0;
    for (unsigned b = 0; b < 16538; ++b) {
        surface.platter += 3462784u;
        oldsim::surface_event(surface, control(.46), control(.1));
        if (surface.fleck_frame == 64) continue;
        if (surface.heavy) ++pops;
        else ++small;
        grouped += (surface.platter >> 29) == 3;
        const double ratio = static_cast<double>(surface.fleck[0]) / surface.fleck[1];
        require(ratio >= .87 && ratio <= 1.15, "surface pop jumps across stereo field");
    }
    require(small > 120 && small < 340 && pops >= 4 && pops <= 23, "sparse pops among finer dust");
    require(grouped > (small + pops) / 5, "uneven grain around platter");
    surface.vinyl = 0;
    for (unsigned b = 0; b < 4000; ++b) {
        oldsim::surface_event(surface, control(1), control(1));
        require(surface.fleck_frame == 64, "tape must not fire record pops");
    }
    require(rms(12000, 2) < .45 * rms(1000, 2), "cassette playback roll-off");
    Fixture pump;
    pump.p[5] = control(1);
    for (unsigned b=0; b<500; ++b) {
        std::fill(pump.left,pump.left+64,control(.06));
        std::fill(pump.right,pump.right+64,control(b<200 ? .85 : .06));
        pump.run();
        if (b==180) require(pump.left[63] < control(.03), "hot right channel should duck the left");
        if (b==499) require(pump.left[63] > control(.06), "linked gain should recover");
    }
    // Every corner, fast automation, signed out-of-range controls, full-scale
    // alternating inputs and resets: also run under undefined/address sanitizers.
    Fixture stress;
    unsigned random = 123;
    for (unsigned b = 0; b < 5000; ++b) {
        for (unsigned k = 0; k < 8; ++k) {
            random = random * 1664525u + 1013904223u;
            stress.p[k] = b < 256 ? ((b >> k) & 1 ? 2147483647 : 0) : static_cast<int>(random);
        }
        for (unsigned i = 0; i < 64; ++i) {
            stress.left[i] = i & 1 ? 2147483647 : (-2147483647 - 1);
            stress.right[i] = -(stress.left[i] / 2);
        }
        if (b == 2500)
            oldsim::initialize(stress.state);
        stress.run();
        require(stress.state.delay[0] >= 4 * 65536 && stress.state.delay[1] <= 1500 * 65536,
                "read head escaped line");
    }
    std::printf("PASS: Old Sim delay, stale scratch, reset, stereo, routing, "
                "bandwidth, Squeeze and control stress; clean 16k/1k %.4f\n",
                high / mid);
}
