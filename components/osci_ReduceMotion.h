#pragma once

namespace osci {

// Whether the system asks for less motion (macOS: Accessibility > Display >
// Reduce motion; Windows: Show animations off). Things then fade rather than
// slide, glide or zoom. Read at most once a second, so it is cheap to ask
// whenever something starts to move.
bool reduceMotion();

} // namespace osci
