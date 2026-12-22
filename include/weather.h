#pragma once
#include <stdint.h>

namespace weather {

enum class Sky : uint8_t { Unknown, Clear, PartlyCloudy, Cloudy, Fog, Drizzle, Rain, Storm, Snow, Wind, Count };
enum class Period : uint8_t { Morning, Afternoon, Night };

struct Conditions {
  Sky sky = Sky::Unknown;
  int8_t celsius = 0;
  uint8_t daylight = 0;
  bool known() const { return sky > Sky::Unknown && sky < Sky::Count; }
};

struct City {
  char name[48]{}, region[32]{}, country[3]{};
  int16_t latitude = 0, longitude = 0;  // city coordinates in hundredths of a degree
};

constexpr int MAX_CITIES = 5;
enum class Request { Scheduled, Refresh, Locate };
void load();
void forget(const char *ssid);
const City &city();
Conditions at(uint32_t now);
Period period(unsigned localHour, Conditions conditions);
uint32_t nextChange(uint32_t now);
// The caller owns the Wi-Fi connection. These never change calendar data or errors.
bool refresh(uint32_t now, Request request = Request::Scheduled, const City *choice = nullptr);
int search(const char *query, City *matches);  // -1 on error, otherwise 0..MAX_CITIES

}  // namespace weather
