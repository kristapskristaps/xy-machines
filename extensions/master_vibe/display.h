#pragma once
#include <opxy/page_header.hpp>
namespace opxy {
namespace extensions {
namespace master_vibe {
using Frame = draw::Frame<0, 0, 21, 16, 1>;
struct DisplayState {
  draw::PageHeader header;
  i32 clock;
};
void display_reset(DisplayState &);
void display_parameter_reset(DisplayState &, u32);
void display(DisplayState &, const draw::Input &, Frame &);
} // namespace master_vibe
} // namespace extensions
} // namespace opxy
