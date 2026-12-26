// Meeting and reminder chimes on the ES8311 codec and the board's little speaker.
//
// The codec register sequence follows Espressif's ES8311 driver in esp_codec_dev 1.3.4
// (Apache-2.0, Copyright 2023 Espressif Systems (Shanghai) CO LTD), as vendored by
// InkBoy (github.com/kuslota/esp32-ws154, components/game_audio). The playback-only
// low-power writes at the end are InkBoy's measured setup (MIT License,
// Copyright (c) 2026 kuslota): ADC path off, about 8 mA less at the same loudness.
//
// The audio rail (GPIO42) is off except while a chime plays, so it costs nothing in sleep.
#include <ESP_I2S.h>
#include <Wire.h>
#include <math.h>
#include "app.h"

static constexpr uint8_t ES8311_ADDR = 0x18;
static constexpr uint32_t RATE = 32000;  // MCLK 8.192 MHz = 256 x fs
static constexpr uint8_t VOLUME = 0xBF;  // DAC volume register: 0xBF = 0 dB, 0.5 dB steps

static bool codecWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(ES8311_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool codecStart() {
  static const uint8_t seq[][2] = {
      // es8311_open(): slave mode, MCLK from the pin
      {0x44, 0x08}, {0x44, 0x08},  // I2C noise immunity (written twice, as Espressif does)
      {0x01, 0x30}, {0x02, 0x00}, {0x03, 0x10}, {0x16, 0x24}, {0x04, 0x10}, {0x05, 0x00},
      {0x0B, 0x00}, {0x0C, 0x00}, {0x10, 0x1F}, {0x11, 0x7F}, {0x00, 0x80},
      {0x01, 0x3F}, {0x06, 0x03},  // clocks on; BCLK = MCLK / 4, not inverted
      {0x13, 0x10}, {0x1B, 0x0A}, {0x1C, 0x6A}, {0x44, 0x58},
      // set_fs(): I2S, 16-bit, and the 256 x fs clock dividers
      {0x09, 0x0C}, {0x0A, 0x0C}, {0x02, 0x00}, {0x05, 0x00}, {0x03, 0x10}, {0x04, 0x10},
      {0x07, 0x00}, {0x08, 0xFF},
      // es8311_start(), DAC only
      {0x00, 0x80}, {0x01, 0x3F}, {0x09, 0x0C}, {0x0A, 0x4C}, {0x17, 0xBF}, {0x0E, 0x02},
      {0x12, 0x00}, {0x14, 0x1A}, {0x0D, 0x01}, {0x15, 0x40}, {0x37, 0x08}, {0x45, 0x00},
      // InkBoy's playback-only, low-power setup
      {0x0F, 0x84}, {0x0E, 0x66}, {0x0D, 0x31}, {0x01, 0x35}, {0x13, 0x00}, {0x00, 0x84},
      // volume, unmute
      {0x32, VOLUME}, {0x31, 0x00},
  };
  for (auto &w : seq)
    if (!codecWrite(w[0], w[1])) return false;
  return true;
}

static void codecStop() {
  codecWrite(0x31, 0x60);  // mute
  codecWrite(0x32, 0x00);
  codecWrite(0x0E, 0xFF);  // power everything down (es8311_suspend)
  codecWrite(0x12, 0x02);
  codecWrite(0x14, 0x00);
  codecWrite(0x0D, 0xFA);
  codecWrite(0x00, 0x00);
}

// Use distinct rhythms at the same codec gain. Zero Hz is a rest. A note with a
// top is one syllable of Rabisco, the bird: it glides from hz to top and on to end, like a
// real one. Trills repeat it, with a rest after each.
struct Note { float hz; unsigned ms; float top = 0, end = 0; unsigned rest = 0, times = 1; };
struct Phrase { const Note *notes; unsigned count, repeats, gap; };

static Phrase phrase(Chime kind, Ringtone tone) {
  static constexpr Note drops[] = {{1046.5f, 230}, {1318.5f, 190}, {1568, 590}};
  static constexpr Note call[] = {{1318.5f, 380}, {1046.5f, 600}};
  static constexpr Note pulse[] = {{1318.5f, 200}, {0, 65}, {1318.5f, 200}, {0, 65}, {1760, 520}};
  static constexpr Note reminder[] = {{1568, 450}};
  static constexpr Note meeting[] = {{1318.5f, 450}, {1046.5f, 700}};
  // Both alerts of a bird share its voice and its "piu". Reminders end on the
  // falling call. A start is longer, and its Chirp ends on a rise.
  static constexpr Note chirpReminder[] = {{3000, 130, 4700, 2300, 70, 2}};
  static constexpr Note chirpStart[] = {{3000, 130, 4700, 2300, 70, 2}, {2500, 200, 2700, 4600}};
  static constexpr Note songReminder[] = {{2600, 140, 3100, 3000, 60}, {3700, 110, 3900, 3300, 60},
                                          {3200, 42, 4700, 3300, 23, 12}, {3000, 130, 4700, 2300}};
  static constexpr Note songStart[] = {{2600, 140, 3100, 3000, 60, 2}, {2900, 60, 3200, 4600, 40, 5},
                                       {3900, 38, 5000, 3900, 20, 14}, {3000, 130, 4700, 2300, 70, 2}};
  const bool start = kind == Chime::Meeting;
  switch (tone) {
    case Ringtone::Drops: return {drops, 3, 2, 280};
    case Ringtone::Call:  return {call, 2, 3, 260};
    case Ringtone::Pulse: return {pulse, 5, 4, 400};
    case Ringtone::Chirp: return start ? Phrase{chirpStart, 2, 3, 400} : Phrase{chirpReminder, 1, 3, 300};
    case Ringtone::Birdsong: return start ? Phrase{songStart, 4, 2, 450} : Phrase{songReminder, 4, 2, 400};
    default: return kind == Chime::Reminder ? Phrase{reminder, 1, 1, 0} : Phrase{meeting, 2, 1, 0};
  }
}

unsigned chimeDurationMs(Chime kind, Ringtone tone) {
  const Phrase p = phrase(kind, tone);
  unsigned ms = 0;
  for (unsigned i = 0; i < p.count; i++) ms += (p.notes[i].ms + p.notes[i].rest) * p.notes[i].times;
  return ms * p.repeats + p.gap * (p.repeats - 1);
}

static float ease(float x) { return x >= 1 ? 1 : x * x * (3 - 2 * x); }

// A bird sweeps its pitch and swells instead of ringing. Keep the phase running
// through the glide, and fade over the last 40% so no syllable ends abruptly.
static float birdSample(const Note &n, int i, int total, float &phase) {
  constexpr float turn = 0.3f;  // where the pitch reaches its top
  const float x = i / (float)total;
  const float hz = x < turn ? n.hz + (n.top - n.hz) * ease(x / turn)
                            : n.top + (n.end - n.top) * ease((x - turn) / (1 - turn));
  phase += hz / RATE;
  phase -= (int)phase;
  const float env = ease(i / (0.006f * RATE)) * ease((total - i - 1) / (0.4f * total));
  return env * (sinf(2 * PI * phase) + 0.15f * sinf(4 * PI * phase)) / 1.15f;
}

// One bell-like note or bird syllable. Check buttons between 8 ms audio blocks so a long
// preview or alert can be silenced without waiting out all the repeats.
static bool playNote(I2SClass &i2s, const Note &note, float amp) {
  static int16_t buf[256 * 2];
  const float hz = note.hz;
  const int total = RATE * note.ms / 1000;
  const float tau = note.ms / 1000.0f / 4.0f;
  float phase = 0;
  for (int done = 0; done < total;) {
    if (digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_BTN_PWR) == LOW) return false;
    const int n = min(256, total - done);
    if (!hz) memset(buf, 0, n * 4);
    else if (note.top) for (int i = 0; i < n; i++) {
      buf[2 * i] = buf[2 * i + 1] = (int16_t)(amp * birdSample(note, done + i, total, phase) * 32767);
    }
    else for (int i = 0; i < n; i++) {
      const float t = (done + i) / (float)RATE;
      const float attack = min(1.0f, t / 0.004f);  // 4 ms fade-in: no click
      const float release = min(1.0f, (total - done - i - 1) / (0.004f * RATE));
      const float env = attack * expf(-t / tau) * release;
      const float s = sinf(2 * PI * hz * t) + 0.3f * sinf(4 * PI * hz * t);
      const int16_t v = (int16_t)(amp * env * s / 1.3f * 32767);
      buf[2 * i] = buf[2 * i + 1] = v;
    }
    i2s.write((uint8_t *)buf, n * 4);
    done += n;
  }
  return true;
}

static void playPhrase(I2SClass &i2s, Chime kind) {
  const Ringtone tone = kind == Chime::Reminder ? cfg.reminderTone : cfg.meetingTone;
  const Phrase p = phrase(kind, tone);
  // A small speaker and the ear both favor the bird's 2 to 5 kHz.
  const float amp = tone == Ringtone::Chirp || tone == Ringtone::Birdsong ? 0.45f
                    : tone == Ringtone::Short && kind == Chime::Reminder ? 0.5f : 0.6f;
  for (unsigned repeat = 0; repeat < p.repeats; repeat++) {
    if (repeat && !playNote(i2s, {0, p.gap}, 0)) return;
    for (unsigned i = 0; i < p.count; i++) {
      const Note &note = p.notes[i];
      for (unsigned n = 0; n < note.times; n++)
        if (!playNote(i2s, note, amp) || !playNote(i2s, {0, note.rest}, 0)) return;
    }
  }
  playNote(i2s, {0, 60}, 0);  // drain the DMA before muting
}

void playChime(Chime kind) {
  gpio_hold_dis((gpio_num_t)PIN_AUDIO_PWR);
  digitalWrite(PIN_AUDIO_PWR, LOW);  // rail on
  pinMode(PIN_PA_EN, OUTPUT);
  digitalWrite(PIN_PA_EN, LOW);
  delay(30);

  I2SClass i2s;
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DOUT, -1, PIN_I2S_MCLK);
  if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    LOG("chime: I2S failed\n");
  } else if (!codecStart()) {
    LOG("chime: codec not answering\n");
  } else {
    delay(20);
    digitalWrite(PIN_PA_EN, HIGH);  // amplifier on only once the codec is unmuted
    delay(20);
    playPhrase(i2s, kind);
    digitalWrite(PIN_PA_EN, LOW);
    codecStop();
    LOG("chime played\n");
  }
  i2s.end();
  digitalWrite(PIN_PA_EN, LOW);
  digitalWrite(PIN_AUDIO_PWR, HIGH);  // rail off
  // A stop press must not also act on a menu or immediately wake the badge.
  if (digitalRead(PIN_BTN_PWR) == LOW || digitalRead(PIN_BTN_BOOT) == LOW) waitRelease();
}
