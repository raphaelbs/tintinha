#pragma once

#include "app.h"

namespace timeline {

constexpr int past = AGENDA_HISTORY_S / 60;
constexpr int ahead = AGENDA_AHEAD_S / 60;
constexpr int left = 10, right = 190;
constexpr int x(int delta) {
  return left + ((delta + past) * (right - left) + (past + ahead) / 2) / (past + ahead);
}
static_assert(x(15) - x(0) == 9, "A quarter-hour block should be nine pixels wide");

enum class Kind : uint8_t { Past, Other, Featured };

// Use the very same collection of blocks for the retained view hash and the
// drawing. Paint the selected event last so overlaps can't erase it.
template<typename Draw>
void blocks(const View &v, const Event &featured, Draw draw) {
  const auto project = [&](const Event &e, Kind kind) {
    const int start = int(e.s / 60) - int(v.now / 60);
    const int end = int(e.e / 60) - int(v.now / 60);
    const int l = x(max(-past, min(start, ahead)));
    const int r = x(max(-past, min(end, ahead)));
    draw(l, max(1, r - l), kind, end > ahead);
  };
  for (int i = 0; i < st.n; ++i) {
    const Event &e = st.ev[i];
    if (&e == &featured || e.e <= e.s || e.e <= v.now - AGENDA_HISTORY_S ||
        e.s >= v.now + AGENDA_AHEAD_S || (e.s > v.now && *dayLabel(e.s, v.now)) ||
        !eventAlerts(e)) continue;
    project(e, e.e <= v.now ? Kind::Past : Kind::Other);
  }
  project(featured, Kind::Featured);
}

}  // namespace timeline
