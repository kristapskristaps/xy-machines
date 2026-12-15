#pragma once
#include <opxy/page_header.hpp>
#include <opxy/output_levels.hpp>
namespace genpress {
using Frame = opxy::draw::LargeFrame<0,0,95,16,1>;
struct DisplayState { opxy::draw::PageHeader header; opxy::i32 phase, level; };
}
