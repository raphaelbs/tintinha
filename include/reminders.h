#pragma once
#include <stdint.h>

// Stored in Settings. The first two slots are ready for 10 min and
// 1 min, but an existing badge won't start making extra sounds after an update.
constexpr int MAX_REMINDERS = 5;
constexpr int MAX_LEAD_MIN = 60;
struct ReminderSettings {
  uint8_t count = 0;
  uint8_t minutes[MAX_REMINDERS] = {10, 1, 5, 15, 30};
  bool sound = true;

  void adjust(int slot, int delta);
};

// Rebuilt from the calendar on each wake. Only the last delivered time needs
// to survive deep sleep, even when a sync reorders or replaces events.
struct ReminderPlan {
  uint32_t nextAt = UINT32_MAX;
  uint32_t latestAt = 0;
  uint32_t start = 0;  // meeting to show next to the bell
  uint8_t step = 0;    // how many of its reminders have passed

  void consider(const ReminderSettings &settings, uint32_t now, uint32_t meetingStart);
  bool takeDue(uint32_t now, uint32_t &lastDelivered) const;
  // Round up until the meeting actually starts. Count relative to the event
  // even when its starting second isn't :00.
  uint32_t minutesLeft(uint32_t now) const {
    return start > now ? 1 + (start - now - 1) / 60 : 0;
  }
  uint32_t nextMinuteAt(uint32_t now) const {
    const uint32_t minutes = minutesLeft(now);
    return minutes ? start - (minutes - 1) * 60 : UINT32_MAX;
  }
};
