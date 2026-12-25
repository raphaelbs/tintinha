#pragma once
#include <Arduino.h>

namespace sim {
// The firmware draws into the GFX buffer. The panel mock independently
// reconstructs a target from the two masks. Compare them even between poses.
struct Scan {
  Frame drawing, target;
  std::array<uint8_t, 40000> level;  // 0..8 short pulses, LSB first within a byte
};

inline FILE *trace = nullptr;
inline const char *sequence = nullptr;
inline size_t checkedScans = 0;

inline void auditScan(const uint8_t *drawing, const uint8_t *level, bool hold) {
  static std::vector<Scan> burst;
  static bool failed = false;
  const size_t first = panelLog().holds.empty() ? 0 : panelLog().holds.back();
  const size_t number = panelLog().holds.size() + 1;
  ++checkedScans;
  if (trace) {
    auto &scan = burst.emplace_back();
    memcpy(scan.drawing.data(), drawing, scan.drawing.size());
    scan.target = panelLog().panel;
    memcpy(scan.level.data(), level, scan.level.size());
  }

  if (memcmp(drawing, panelLog().panel.data(), panelLog().panel.size())) {
    int wrong = 0;
    for (size_t i = 0; i < panelLog().panel.size(); i++)
      wrong += __builtin_popcount(drawing[i] ^ panelLog().panel[i]);
    fprintf(stderr, "FAIL  %s #%zu scan %zu: %d pixels disagree with the drawing\n",
            sequence ? sequence : "motion", number, panelLog().scans.size() - first + 1, wrong);
    failed = true;
  }
  if (!hold) return;

  // Also catch a redraw of an earlier pose even if both masks match it.
  bool landed = false;
  for (size_t i = first; i < panelLog().scans.size(); ++i) {
    if (panelLog().scans[i] == panelLog().panel) landed = true;
    else if (landed) {
      fprintf(stderr, "FAIL  %s #%zu scan %zu: target changed after landing\n",
              sequence ? sequence : "motion", number, i - first + 1);
      failed = true;
      break;
    }
  }
  // Save selected examples and any unexpected failure, including HOLD.
  // Only retain one burst in memory. The release gate needs no trace file.
  if (trace && (sequence || failed)) {
    fprintf(trace, "%zu %zu %s\n", burst.size(), number, sequence ? sequence : "motion");
    for (const auto &scan : burst) {
      fwrite(scan.drawing.data(), 1, scan.drawing.size(), trace);
      fwrite(scan.target.data(), 1, scan.target.size(), trace);
      fwrite(scan.level.data(), 1, scan.level.size(), trace);
    }
    if (ferror(trace) || fflush(trace)) {
      perror("write motion trace");
      exit(EXIT_FAILURE);
    }
  }
  burst.clear();
  if (failed) exit(EXIT_FAILURE);
}
}  // namespace sim
