#include "reminders.h"

void ReminderSettings::adjust(int slot, int delta) {
  int value = minutes[slot];
  for (;;) {
    value = 1 + (value - 1 + delta + MAX_LEAD_MIN) % MAX_LEAD_MIN;
    int other = 0;
    while (other < MAX_REMINDERS && minutes[other] != value) other++;
    if (other >= count) {
      // Swap with a hidden slot so increasing the count later never adds a duplicate.
      if (other < MAX_REMINDERS) minutes[other] = minutes[slot];
      minutes[slot] = value;
      return;
    }
    delta = delta > 0 ? 1 : -1;  // skip times already in use
  }
}

void ReminderPlan::consider(const ReminderSettings &settings, uint32_t now, uint32_t meetingStart) {
  if (meetingStart <= now) return;
  uint32_t latest = 0;
  uint8_t elapsed = 0;
  for (int i = 0; i < settings.count; i++) {
    const uint32_t lead = settings.minutes[i] * 60u;
    if (!lead || lead >= meetingStart) continue;
    const uint32_t at = meetingStart - lead;
    if (at > now) {
      if (at < nextAt) nextAt = at;
    } else {
      if (at > latest) latest = at;
      elapsed++;
    }
  }
  // Coalesce simultaneous reminders. Prefer the meeting starting first on ties.
  if (latest && (latest > latestAt || (latest == latestAt && meetingStart < start))) {
    latestAt = latest;
    start = meetingStart;
    step = elapsed;
  }
}

bool ReminderPlan::takeDue(uint32_t now, uint32_t &lastDelivered) const {
  if (latestAt <= lastDelivered) return false;
  lastDelivered = latestAt;
  // Allow time for the RTC wake, a sync or a short menu visit. Never catch up
  // on old sounds when a calendar is first downloaded or reminders are enabled.
  return now - latestAt < 60;
}
