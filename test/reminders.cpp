// Host test. No Arduino or board required.
// c++ -std=c++17 -Iinclude src/reminders.cpp test/reminders.cpp -o /tmp/reminders && /tmp/reminders
#include <cassert>
#include <initializer_list>
#include "reminders.h"

constexpr uint32_t start = 1800000000;

static ReminderPlan plan(const ReminderSettings &settings, uint32_t now,
                         std::initializer_list<uint32_t> starts = {start}) {
  ReminderPlan r;
  for (uint32_t s : starts) r.consider(settings, now, s);
  return r;
}

static void twoReminders() {
  ReminderSettings settings;
  uint32_t last = 0;
  assert(!settings.count);
  assert(plan(settings, start - 601).nextAt == UINT32_MAX);
  assert(!plan(settings, start - 600).takeDue(start - 600, last));

  settings.count = 2;
  auto r = plan(settings, start - 601);
  assert(r.nextAt == start - 600 && !r.start);
  assert(!r.minutesLeft(start - 601) && r.nextMinuteAt(start - 601) == UINT32_MAX);
  r = plan(settings, start - 599);  // RTC alarm + 1 s
  assert(r.takeDue(start - 599, last));
  assert(r.nextAt == start - 60 && r.start == start && r.step == 1);
  assert(!plan(settings, start - 585).takeDue(start - 585, last));  // another wake
  r = plan(settings, start - 60);
  assert(r.takeDue(start - 60, last));
  assert(r.nextAt == UINT32_MAX && r.start == start && r.step == 2);
  r = plan(settings, start);
  assert(!r.start && !r.takeDue(start, last));  // only the meeting-start chime
  assert(plan(settings, start + 1).nextAt == UINT32_MAX);
  assert(plan(settings, start + 86400 - 600, {start + 86400}).takeDue(start + 86400 - 600, last));
}

static void countdown() {
  ReminderSettings settings;
  settings.count = 1;
  settings.minutes[0] = 60;
  const uint32_t event = start + 37;
  for (uint32_t seconds = 3600; seconds; seconds--) {
    const uint32_t now = event - seconds;
    const auto r = plan(settings, now, {event});
    const uint32_t minutes = (seconds + 59) / 60;
    assert(r.minutesLeft(now) == minutes);
    assert(r.nextMinuteAt(now) == event - (minutes - 1) * 60);
    assert(r.nextMinuteAt(now) > now && r.nextMinuteAt(now) <= now + 60);
  }
  const auto r = plan(settings, event, {event});
  assert(!r.minutesLeft(event) && r.nextMinuteAt(event) == UINT32_MAX);
}

static void changesAndDelays() {
  ReminderSettings settings;
  settings.count = 2;
  uint32_t last = 0;
  // No stale sounds on first sync. A short delay still delivers the next one.
  assert(!plan(settings, start - 540).takeDue(start - 540, last));
  assert(plan(settings, start - 30).takeDue(start - 30, last));
  assert(!plan(settings, start - 29).takeDue(start - 29, last));
  assert(!plan(settings, start - 28, {}).start);  // cancelled
  auto r = plan(settings, start - 28, {start + 900});  // moved
  assert(!r.start && r.nextAt == start + 300);
  assert(plan(settings, start + 300, {start + 900}).takeDue(start + 300, last));
}

static void overlappingMeetings() {
  ReminderSettings settings;
  settings.count = 2;
  uint32_t last = 0;
  // The next reminder can belong to a later meeting.
  auto r = plan(settings, start - 400, {start, start + 300});
  assert(r.start == start && r.nextAt == start - 300);
  r = plan(settings, start - 300, {start, start + 300});
  assert(r.start == start + 300 && r.nextAt == start - 60);
  assert(r.takeDue(start - 300, last));
  // One sound if one's 1-minute reminder and another's 10-minute reminder coincide.
  r = plan(settings, start - 60, {start + 540, start});
  assert(r.start == start && r.step == 2 && r.nextAt == start + 480);
  assert(r.takeDue(start - 60, last));
  assert(!plan(settings, start - 59, {start, start + 540}).takeDue(start - 59, last));
}

static void editing() {
  ReminderSettings settings;
  settings.count = 2;
  settings.adjust(0, -5);
  assert(settings.minutes[0] == 5 && settings.minutes[2] == 10);  // hidden slot
  settings.adjust(1, -1);
  assert(settings.minutes[1] == 60);
  settings.adjust(1, 1);
  assert(settings.minutes[1] == 1);
  settings.count = MAX_REMINDERS;
  settings.adjust(0, 5);  // 10 is in use
  assert(settings.minutes[0] == 11);
  for (int i = 0; i < MAX_REMINDERS; i++) {
    for (int j = 0; j < MAX_LEAD_MIN; j++) {
      settings.adjust(i, 1);
      assert(settings.minutes[i] >= 1 && settings.minutes[i] <= MAX_LEAD_MIN);
      for (int k = 0; k < MAX_REMINDERS; k++)
        assert(k == i || settings.minutes[k] != settings.minutes[i]);
    }
  }
}

int main() {
  twoReminders();
  countdown();
  changesAndDelays();
  overlappingMeetings();
  editing();
}
