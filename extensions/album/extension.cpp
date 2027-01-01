/// @file Album's MIX page for the experimental native stereo recorder.
#include <opxy/extension.hpp>
#include <opxy/extension/Recorder.hpp>

#include "panel.hpp"

namespace opxy::extensions::album {
using recorder::Operation;
/// The runtime registers MIX only for a queued control subscriber.
/// Acknowledge the chord immediately while the worker reports its outcome.
void control(const Context&, const Control& event, const Actions& actions)
{
    if (event.accepted && event.pressed && event.modifier == 5 && event.key == keys::record &&
        actions.notify) {
        actions.notify("album");
    }
}
extern constexpr Hooks hooks = Hooks().with_queued_control(control);
/// Transport keys on the expanded page only.
Operation recorderKey(u32 key)
{
    if (key == recorder::kHeldStop) {
        return Operation::DeleteMenu;
    }
    if (key == 51) {
        return Operation::PlayPause;
    }
    if (key == 52) {
        return Operation::Stop;
    }
    if (key == 53 || key == 54) {
        return Operation::Select;
    }
    return Operation::Ignore;
}
/// Physical encoder number, zero-based.
Operation recorderTurn(u32 position)
{
    if (position == 0) {
        return Operation::Select;
    }
    if (position == 1) {
        return Operation::Seek;
    }
    if (position == 2) {
        return Operation::Level;
    }
    return Operation::Ignore;
}
/// Draw into the borrowed compositor surface, never into a project asset.
void recorderPanel(const recorder::Panel& panel)
{
    album_view::draw(panel);
}
} // namespace opxy::extensions::album
