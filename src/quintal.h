// Only ui.cpp includes this file. The generated sprites live in flash, ready
// for drawBitmap. No decoder, allocation or scaling runs on the badge.
// Each scene carries its own calendar drawing, so choosing the resting picture
// also chooses the one for a sync.
#pragma once
#include "quintal_data.h"

namespace quintal {
using weather::Period;
using weather::Sky;

static const Sprite &outfit(Costume costume) {
  switch (costume) {
    case C_PARTY: return holiday_party;
    case C_XMAS: return holiday_xmas;
    case C_MASK: return holiday_mask;
    case C_BUNNY: return holiday_bunny;
    case C_FLAG: return holiday_flag;
    case C_HARDHAT: return holiday_hardhat;
    case C_BALLOON: return holiday_balloon;
    case C_FLOWER: return holiday_flower;
    case C_SUNGLASSES: return holiday_sunglasses;
    case C_CROWN: return holiday_crown;
    case C_LANTERN: return holiday_lantern;
    case C_NONE: return happy;
  }
  return happy;
}

// The first entry is a time-of-day scene with no forecast symbols. Keep the
// remaining columns in weather::Sky order. A row is one period and one mood.
#define SKY_ROW(prefix, offline) {offline, prefix##_clear, prefix##_partly_cloudy, prefix##_cloudy, \
                                  prefix##_fog, prefix##_drizzle, prefix##_rain, prefix##_storm, \
                                  prefix##_snow, prefix##_wind}
static constexpr Sprite scenes[][3][10] = {
    {SKY_ROW(morning, breakfast), SKY_ROW(afternoon, afternoon_unknown), SKY_ROW(night, night_unknown)},
    {SKY_ROW(happy_morning, happy_morning_unknown), SKY_ROW(happy_afternoon, happy),
     SKY_ROW(happy_night, happy_night_unknown)},
    {SKY_ROW(sleep_morning, sleep_morning_unknown), SKY_ROW(sleep_afternoon, sleep_afternoon_unknown),
     SKY_ROW(sleep_night, sleep)},
};
#undef SKY_ROW
static_assert((int)Sky::Count == 10 && (int)Period::Night == 2, "Update the Quintal weather table");

static const Sprite &picture(const View &v) {
  switch (v.mood) {
    case Mood::Normal: case Mood::Happy: case Mood::Sleep: {
      const int row = v.mood == Mood::Normal ? 0 : v.mood == Mood::Happy ? 1 : 2;
      if (!cfg.weatherEnabled) return row == 0 ? idle : row == 1 ? happy : sleep;
      const int sky = v.conditions.known() ? (int)v.conditions.sky : 0;
      return scenes[row][(int)v.period][sky];
    }
    case Mood::Party: return friday;
    case Mood::Focus: return focused;
    case Mood::Tired: return tired;
    case Mood::Sick: return sick;
    case Mood::Hungry: return hungry;
    case Mood::Eating: return charging;
    case Mood::Holiday: return outfit(v.holiday.costume);
  }
  return idle;
}
}  // namespace quintal
