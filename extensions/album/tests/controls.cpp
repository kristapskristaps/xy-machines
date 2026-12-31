#include "extension.cpp"

using namespace opxy;
using namespace opxy::recorder;
using namespace opxy::extensions::album;

namespace {
struct Surface {
    u32 count;
    bool clipped;
};
void fill(void* context, u32 x, u32 y, u32 w, u32 h, unsigned short)
{
    auto& surface = *static_cast<Surface*>(context);
    ++surface.count;
    if (x >= 480 || y >= 220 || w > 480 - x || h > 220 - y) {
        surface.clipped = true;
    }
}
} // namespace

int main()
{
    if (recorderKey(51) != Operation::PlayPause || recorderKey(52) != Operation::Stop ||
        recorderKey(53) != Operation::Select || recorderKey(54) != Operation::Select ||
        recorderKey(50) != Operation::Ignore) {
        return 1;
    }
    if (recorderTurn(0) != Operation::Select || recorderTurn(1) != Operation::Seek ||
        recorderTurn(2) != Operation::Level || recorderTurn(3) != Operation::Ignore) {
        return 2;
    }
    for (u32 phase = Ready; phase <= Underrun; ++phase) {
        for (u32 full = 0; full < 2; ++full) {
            Surface surface{};
            recorderPanel({static_cast<Phase>(phase), full != 0, 9999, 8115, 8115, 100, 65535,
                           &surface, fill});
            if (surface.clipped || (surface.count == 0) != (phase == Ready && !full)) {
                return 3 + phase;
            }
        }
    }
    return 0;
}
