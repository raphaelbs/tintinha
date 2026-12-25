// The smallest Arduino a drawing needs: a clock and pins that do nothing.
#pragma once
#include <core.h>

namespace sim {
inline uint32_t clock = 0;
inline PanelLog shown;
inline PanelLog &panelLog() { return shown; }
}  // namespace sim

constexpr int LOW = 0, HIGH = 1;
inline uint32_t millis() { return sim::clock; }
inline void delay(uint32_t ms) { sim::clock += ms; }
inline void digitalWrite(int, int) {}
