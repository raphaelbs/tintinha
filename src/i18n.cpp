#include "app.h"

static const char *const TABLE[S_COUNT][LANG_COUNT] = {
#define I18N_ROW(id, ...) {__VA_ARGS__},
    I18N_STRINGS(I18N_ROW)
#undef I18N_ROW
};

static const char *const LANG_NAMES[LANG_COUNT] = {"English", "Português", "Español", "Français", "Deutsch", "中文"};

static const char *const DAYS[LANG_COUNT][7] = {
    {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
    {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"},
    {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"},
    {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"},
    {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"},
    {"周日", "周一", "周二", "周三", "周四", "周五", "周六"},
};

static uint8_t lang() { return cfg.lang < LANG_COUNT ? cfg.lang : LANG_EN; }

const char *tr(Str s) { return s < S_COUNT ? TABLE[s][lang()] : ""; }
const char *langName(uint8_t l) { return LANG_NAMES[l < LANG_COUNT ? l : 0]; }
const char *dayName(int wd) { return DAYS[lang()][((wd % 7) + 7) % 7]; }
bool langIsCjk() { return lang() == LANG_ZH; }
