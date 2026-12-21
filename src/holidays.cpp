// National holidays of the country that goes with the chosen language:
// Português = Brazil, English = USA, Español = Spain, Français = France,
// Deutsch = Germany, 中文 = China. Each comes with a costume for Tintinha.
// Easter-based dates are computed; Chinese lunar dates come from a table (2025-2035).
#include <Arduino.h>
#include "app.h"

struct Fixed { uint8_t m, d; const char *name; Costume c; };
struct FromEaster { int16_t offset; const char *name; Costume c; };
// n-th weekday of a month (n = -1: last). wd: 0 = Sunday.
struct Nth { uint8_t m, wd; int8_t n; const char *name; Costume c; };

// ---- Brazil
static const Fixed BR_FIXED[] = {
  {1, 1, "Ano Novo", C_PARTY}, {4, 21, "Tiradentes", C_FLAG}, {5, 1, "Dia do Trabalho", C_HARDHAT},
  {9, 7, "Independência", C_FLAG}, {10, 12, "N. Sra. Aparecida", C_BALLOON}, {11, 2, "Finados", C_FLOWER},
  {11, 15, "República", C_FLAG}, {11, 20, "Consciência Negra", C_SUNGLASSES},
  {12, 24, "Véspera de Natal", C_XMAS}, {12, 25, "Natal", C_XMAS}, {12, 31, "Réveillon", C_PARTY},
};
static const FromEaster BR_EASTER[] = {
  {-48, "Carnaval", C_MASK}, {-47, "Carnaval", C_MASK}, {-2, "Sexta-feira Santa", C_BUNNY},
  {0, "Páscoa", C_BUNNY}, {60, "Corpus Christi", C_SUNGLASSES},
};
// ---- USA (federal)
static const Fixed US_FIXED[] = {
  {1, 1, "New Year's Day", C_PARTY}, {6, 19, "Juneteenth", C_SUNGLASSES}, {7, 4, "Independence Day", C_FLAG},
  {11, 11, "Veterans Day", C_FLAG}, {12, 24, "Christmas Eve", C_XMAS}, {12, 25, "Christmas", C_XMAS},
  {12, 31, "New Year's Eve", C_PARTY},
};
static const Nth US_NTH[] = {
  {1, 1, 3, "MLK Day", C_SUNGLASSES}, {2, 1, 3, "Presidents' Day", C_FLAG}, {5, 1, -1, "Memorial Day", C_FLAG},
  {9, 1, 1, "Labor Day", C_HARDHAT}, {10, 1, 2, "Columbus Day", C_SUNGLASSES}, {11, 4, 4, "Thanksgiving", C_PARTY},
};
// ---- Spain
static const Fixed ES_FIXED[] = {
  {1, 1, "Año Nuevo", C_PARTY}, {1, 6, "Reyes", C_CROWN}, {5, 1, "Día del Trabajo", C_HARDHAT},
  {8, 15, "Asunción", C_SUNGLASSES}, {10, 12, "Fiesta Nacional", C_FLAG}, {11, 1, "Todos los Santos", C_FLOWER},
  {12, 6, "Constitución", C_FLAG}, {12, 8, "Inmaculada", C_SUNGLASSES}, {12, 24, "Nochebuena", C_XMAS},
  {12, 25, "Navidad", C_XMAS}, {12, 31, "Nochevieja", C_PARTY},
};
static const FromEaster ES_EASTER[] = {{-2, "Viernes Santo", C_BUNNY}, {0, "Pascua", C_BUNNY}};
// ---- France
static const Fixed FR_FIXED[] = {
  {1, 1, "Jour de l'An", C_PARTY}, {5, 1, "Fête du Travail", C_FLOWER}, {5, 8, "Victoire 1945", C_FLAG},
  {7, 14, "Fête nationale", C_FLAG}, {8, 15, "Assomption", C_SUNGLASSES}, {11, 1, "Toussaint", C_FLOWER},
  {11, 11, "Armistice", C_FLAG}, {12, 24, "Réveillon", C_XMAS}, {12, 25, "Noël", C_XMAS},
  {12, 31, "Saint-Sylvestre", C_PARTY},
};
static const FromEaster FR_EASTER[] = {
  {0, "Pâques", C_BUNNY}, {1, "Lundi de Pâques", C_BUNNY}, {39, "Ascension", C_SUNGLASSES},
  {50, "Lundi de Pentecôte", C_SUNGLASSES},
};
// ---- Germany
static const Fixed DE_FIXED[] = {
  {1, 1, "Neujahr", C_PARTY}, {5, 1, "Tag der Arbeit", C_HARDHAT}, {10, 3, "Tag der Einheit", C_FLAG},
  {12, 24, "Heiligabend", C_XMAS}, {12, 25, "Weihnachten", C_XMAS}, {12, 26, "2. Weihnachtstag", C_XMAS},
  {12, 31, "Silvester", C_PARTY},
};
static const FromEaster DE_EASTER[] = {
  {-2, "Karfreitag", C_BUNNY}, {0, "Ostern", C_BUNNY}, {1, "Ostermontag", C_BUNNY},
  {39, "Himmelfahrt", C_SUNGLASSES}, {50, "Pfingstmontag", C_SUNGLASSES},
};
// ---- China
static const Fixed CN_FIXED[] = {
  {1, 1, "元旦", C_PARTY}, {5, 1, "劳动节", C_HARDHAT}, {5, 2, "劳动节", C_HARDHAT}, {5, 3, "劳动节", C_HARDHAT},
  {10, 1, "国庆节", C_FLAG}, {10, 2, "国庆节", C_FLAG}, {10, 3, "国庆节", C_FLAG}, {10, 4, "国庆节", C_FLAG},
  {10, 5, "国庆节", C_FLAG}, {10, 6, "国庆节", C_FLAG}, {10, 7, "国庆节", C_FLAG},
};
// Lunar holidays, {month, day} per year from 2025: Spring Festival, Dragon Boat, Mid-Autumn; Qingming (solar).
static const uint8_t CN_LUNAR[][8] = {
  {1, 29, 5, 31, 10, 6, 4, 4},  // 2025
  {2, 17, 6, 19, 9, 25, 4, 5},  // 2026
  {2, 6, 6, 9, 9, 15, 4, 5},    // 2027
  {1, 26, 5, 28, 10, 3, 4, 4},  // 2028
  {2, 13, 6, 16, 9, 22, 4, 4},  // 2029
  {2, 3, 6, 5, 9, 12, 4, 5},    // 2030
  {1, 23, 6, 24, 10, 1, 4, 5},  // 2031
  {2, 11, 6, 12, 9, 19, 4, 4},  // 2032
  {1, 31, 6, 1, 9, 8, 4, 4},    // 2033
  {2, 19, 6, 20, 9, 27, 4, 5},  // 2034
  {2, 8, 6, 10, 9, 16, 4, 5},   // 2035
};

// Days since 1970-01-01 <-> calendar date (H. Hinnant's algorithms).
static int32_t daysFrom(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = y - era * 400;
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return era * 146097 + (int32_t)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

static void civil(int32_t z, int &y, unsigned &m, unsigned &d) {
  z += 719468;
  const int era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = z - era * 146097;
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = yoe + era * 400 + (m <= 2);
}

static int32_t easter(int y) {  // Gregorian (Meeus/Jones/Butcher)
  const int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  const int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  const int mm = (a + 11 * h + 22 * l) / 451;
  return daysFrom(y, (h + l - 7 * mm + 114) / 31, (h + l - 7 * mm + 114) % 31 + 1);
}

static int32_t nthWeekday(int y, unsigned m, unsigned wd, int n) {
  if (n > 0) {
    const int32_t first = daysFrom(y, m, 1);
    return first + (wd + 7 - (first + 4) % 7) % 7 + (n - 1) * 7;
  }
  const int32_t last = daysFrom(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - 1;
  return last - ((last + 4) % 7 + 7 - wd) % 7;
}

template <size_t N>
static bool fixedHit(const Fixed (&t)[N], unsigned m, unsigned d, Holiday &out) {
  for (const Fixed &f : t)
    if (f.m == m && f.d == d) return out = {f.name, f.c}, true;
  return false;
}
template <size_t N>
static bool easterHit(const FromEaster (&t)[N], int32_t day, int y, Holiday &out) {
  const int32_t e = easter(y);
  for (const FromEaster &f : t)
    if (e + f.offset == day) return out = {f.name, f.c}, true;
  return false;
}

bool holidayOn(int32_t day, Holiday &out) {
  int y;
  unsigned m, d;
  civil(day, y, m, d);
  switch (cfg.lang) {
    case LANG_PT: return fixedHit(BR_FIXED, m, d, out) || easterHit(BR_EASTER, day, y, out);
    case LANG_ES: return fixedHit(ES_FIXED, m, d, out) || easterHit(ES_EASTER, day, y, out);
    case LANG_FR: return fixedHit(FR_FIXED, m, d, out) || easterHit(FR_EASTER, day, y, out);
    case LANG_DE: return fixedHit(DE_FIXED, m, d, out) || easterHit(DE_EASTER, day, y, out);
    case LANG_EN:
      if (fixedHit(US_FIXED, m, d, out)) return true;
      for (const Nth &n : US_NTH)
        if (nthWeekday(y, n.m, n.wd, n.n) == day) return out = {n.name, n.c}, true;
      return false;
    case LANG_ZH: {
      if (fixedHit(CN_FIXED, m, d, out)) return true;
      if (y < 2025 || y > 2035) return false;
      const uint8_t *r = CN_LUNAR[y - 2025];
      const int32_t spring = daysFrom(y, r[0], r[1]);
      if (day >= spring - 1 && day <= spring + 3) return out = {"春节", C_LANTERN}, true;
      if (day == daysFrom(y, r[6], r[7])) return out = {"清明节", C_FLOWER}, true;
      if (day == daysFrom(y, r[2], r[3])) return out = {"端午节", C_SUNGLASSES}, true;
      if (day == daysFrom(y, r[4], r[5])) return out = {"中秋节", C_LANTERN}, true;
      return false;
    }
  }
  return false;
}
