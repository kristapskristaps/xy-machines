#include "deck.hpp"
#include <opxy/extension.hpp>
#include <opxy/master_processor.hpp>
namespace opxy {
namespace extensions {
namespace master_vibe {
namespace {
Deck deck;
void reset() { deck.reset(); }
void prepare(Parameters p) { deck.prepare(p); }
void process(i32 *l, i32 *r) { deck.process(l, r); }
} // namespace
extern constexpr Hooks hooks = Hooks();
extern const master::Processor processor = {"vibe", reset, prepare, process};
} // namespace master_vibe
} // namespace extensions
} // namespace opxy
