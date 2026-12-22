# Quintal

Tintinha uses these 109 monochrome illustrations. The badge draws the speech bubble, battery, meeting details, weather reading and country flag separately, so they can follow the user's settings.

| Files | Use |
| --- | --- |
| `idle`, `happy`, `friday`, `sleep`, `focused`, `tired`, `sick`, `hungry`, `charging` | Everyday moods |
| `sleep_sync` | Manual sync during sleep. The calendar in Tintinha's hand is part of the drawing. The speech bubble stays separate. |
| `holiday_*` | Eleven costumes. The white field of `holiday_flag` takes the flag for the selected language. |
| `morning_*`, `afternoon_*`, `night_*` with optional `happy_` or `sleep_` prefix | Nine weather conditions per period and mood, 81 drawings in all |
| `breakfast`, `*_unknown` | Seven extra scenes for missing forecasts. The swing and hammock supply the other two. |

## Replacing an illustration

1. Save a binary PBM with the same name. Use a two-line header consisting of `P4` and `width height`, each followed by a single LF. Keep it at most 118 × 116 pixels. Each row starts on a new byte with black encoded as 1, most significant bit first.
2. Run the [firmware build and simulator](../../SETUP.md#testing-before-a-push). [The packer](../../tools/quintal.py) generates flash-resident bitmap data for both builds. The device never reads a filesystem or decodes a PNG.
3. Inspect the resulting `quintal-*.pbm` screens at 200 × 200. Check the speech bubble on the left and the meeting title below. If the flag template changes, check the 58 × 40 field at offset (58, 10) in all six languages.

[Scene selection](../../src/quintal.h) follows the calendar mood, period and forecast. [The display code](../../src/status.h) places the artwork above the status text. The illustrations began as generated black-and-white drawings and were converted to the display's one-bit format.
