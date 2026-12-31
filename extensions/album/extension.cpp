/// @file Album's MIX page for the experimental native stereo recorder.
#include <opxy/extension.hpp>
#include <opxy/extension/Recorder.hpp>

#include "panel.hpp"

namespace opxy::extensions::album {
using recorder::Operation;
/// The recorder claim supplies a page rather than note or sequencer events.
extern constexpr Hooks hooks{};
/// Transport keys on the expanded page only.
Operation recorderKey(u32 key)
{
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
