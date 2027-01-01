#include "extension.cpp"

using namespace opxy;
using namespace opxy::recorder;
using namespace opxy::extensions::album;

namespace {
u32 notifications;
void notify(const char*)
{
    ++notifications;
}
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
    static_assert(hooks.queued_control == control, "A key claim needs a queued control handler");
    const extensions::Context context{};
    const extensions::Actions actions(nullptr, notify);
    for (u32 flags = 0; flags < 16; ++flags) {
        const extensions::Control event(flags & 1 ? 50 : 51, flags & 2, flags & 4, false, 0,
                                        flags & 8 ? 5 : 1);
        hooks.queued_control(context, event, actions);
        if (notifications != (flags == 15 ? 1u : 0u)) {
            return 20;
        }
    }
    if (recorderKey(kHeldStop) != Operation::DeleteMenu || recorderKey(51) != Operation::PlayPause ||
        recorderKey(52) != Operation::Stop || recorderKey(53) != Operation::Select ||
        recorderKey(54) != Operation::Select || recorderKey(50) != Operation::Ignore) {
        return 1;
    }
    if (recorderTurn(0) != Operation::Select || recorderTurn(1) != Operation::Seek ||
        recorderTurn(2) != Operation::Level || recorderTurn(3) != Operation::Ignore) {
        return 2;
    }
    for (u32 phase = Ready; phase <= Deleting; ++phase) {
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
