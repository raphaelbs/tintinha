# Quintal

Tintinha uses these 216 monochrome illustrations: 108 scenes, each with a second drawing where she looks at a calendar. The badge draws the speech bubble, battery, meeting details, weather reading and country flag separately, so they can follow the user's settings. Rabisco, the little bird, keeps her company in most scenes. Draw him as a round white outline with a dot eye, a short beak and an upturned tail.

| Files | Use |
| --- | --- |
| `idle`, `happy`, `friday`, `sleep`, `focused`, `tired`, `sick`, `hungry`, `charging` | Everyday moods |
| `holiday_*` | Eleven costumes. The white field of `holiday_flag` takes the flag for the selected language. |
| `morning_*`, `afternoon_*`, `night_*` with optional `happy_` or `sleep_` prefix | Nine weather conditions per period and mood, 81 drawings in all |
| `breakfast`, `*_unknown` | Seven extra scenes for missing forecasts. The swing and hammock supply the other two. |
| `sync_*` | One for each file above, shown while the badge syncs. `sync_X` is the scene in `X` with a calendar, in Tintinha's hands or over her face if she is asleep. It tilts with her. |

## Replacing an illustration

1. Save a binary PBM with the same name. A new scene needs its `sync_` drawing too, and a change to one usually belongs in both. The pair must have the same width and height, or [the packer](../../tools/quintal.py) stops the build.
2. Use a two-line header consisting of `P4` and `width height`, each followed by a single LF. Keep it at most 118 × 116 pixels. Each row starts on a new byte with black encoded as 1, most significant bit first.
3. Run the [firmware build and simulator](../../SETUP.md#testing-before-a-push). The packer generates flash-resident bitmap data for both builds. The device never reads a filesystem or decodes a PNG.
4. Inspect the resulting `quintal-*.pbm` and `sync-scene-*.pbm` screens at 200 × 200. Check the speech bubble on the left and the meeting title below. If the flag template changes, check the 58 × 40 field at offset (58, 10) in all six languages. It stays blank in `sync_holiday_flag` too, because the badge paints the flag over both.

[Scene selection](../../src/quintal.h) follows the calendar mood, period and forecast. The generated data ties each scene to its `sync_` drawing, so that choice covers both. [The display code](../../src/status.h) places the artwork above the status text. The illustrations began as generated black-and-white drawings and were converted to the display's one-bit format.
