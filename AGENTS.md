# Working on Tintinha

These rules apply to every change to the firmware. The skills go deeper: [animations](.agents/skills/tintinha-animations/SKILL.md) for anything drawn on the panel and [OTA](.agents/skills/tintinha-ota/SKILL.md) before a release. Every push to `main` that touches the firmware becomes a release that badges install by themselves, so push only when the user asks for it.

## The two buttons

| | Plic | Ploc |
| --- | --- | --- |
| Where | Upper button (BOOT) | Lower button (PWR) |
| Symbol | A falling drop, `\1` in a string | The drop landing in water, `\2` |
| Asleep | Tap: open the menu. Hold: USB mode | Tap: do what the screen offers |
| In the menu | Tap: bring the next item down. Hold: previous item | Tap: open or select. Hold: go back |

- Say Plic and Ploc everywhere people read, and use `PIN_PLIC` and `PIN_PLOC` in the code. BOOT and PWR are only for the board and for flashing. Bip and Pop are the old names.
- The round white bird with a dot eye is Rabisco everywhere people read. Introduce him as "Rabisco, the little bird". Menu names for his sounds stay neutral.
- The screen, the site (`web/site/icons.svg`) and the printed buttons (`docs/case/stl`) share the two symbols. Change one and you change all three.
- Give a tap the same meaning on every screen. Plic moves and Ploc acts. A new shortcut on the sleeping screen belongs to Ploc, and never takes the place of finishing a meeting.

## Always say what a button does

Before you finish a firmware change, ask of each screen it adds or changes: can someone tell what both buttons do, without knowing the badge?

1. **Menus and lists** show a label beside each button, laid with `layMenuKeys` in `src/keys.h`. The word names what a tap does right now, so it follows the selection: **Open**, **Select**, **Back** or **Exit**.
2. **Use one short verb** from the `KEY_*` rows in `include/i18n.h`. A new word needs all six languages and has to fit beside its symbol.
3. **Never cover what is being changed.** Where the label would sit on the selected row, show only the symbol. Questions also show only the symbols, because their two answers are already words.
4. **Leave the layout alone.** Labels sit on top of the screen. Keep the selected name and its value in the gap between the two labels.
5. **A sleeping screen has no labels.** When Ploc does something other than sync, say so with a small button at the top, like the symbol beside **Wi-Fi** when the badge is offline. Show it exactly when the shortcut works.
6. **In a sentence**, write the symbol and where the button is: `Press \2 (bottom) to retry.`

## How labels come and go

- They arrive in the same screen update as the click, never in one of their own. With animations on they slide in solid and get their text on landing.
- They leave after `KEYS_MS` without a click. Each one turns solid black where it is, and the next update shows what was under it. Never clear a label first and ink its place afterward.
- A click always comes first. It interrupts the exit and must count exactly once.
- Plic always climbs. Lists start at the bottom and end with **Back** on top, so the next item is above the selection there too.
- In the carousel the selected drop rests on the ground and only the next items are visible, above it. A tap on Plic brings one down. The selected one is hollow until Ploc fills it and bursts it. The position dots climb the right edge the same way, and no label covers them.

## Keep the panel apart

`lib/epaper154` moves the ink and simulates the panel. It must stay usable without Tintinha, so nothing in it may include a file from outside. What is drawn, the buttons and the settings belong in `src/`. `test/simulate.sh` starts with its example, which builds the library alone.

## Changing a printed part

The STL files in `docs/case` are the source for everything else about the case. After changing, adding or removing one, in the same commit:

1. Run `python3 docs/case/make_3mf.py`. It rebuilds `gotinha-tpu-0.6.3mf` and `gotinha.3mf`, the project people print from, with one plate per material and the variations on plates of their own. A new part needs a place in its `PLATES`. It stops if the front shell lost the slots for the plug straps, so give any other feature that is easy to lose a check there too. `--check` fails while the project is out of date or a part is on no plate.
2. Update `web/site/case.glb`, which the start page and the simulator turn in 3D, and the pictures in `docs/case/images` that show the part. If the outside changed, also redo `web/site/gotinha.webp`, `web/site/gotinha-keys.webp` and `docs/badge-3d.gif`.
3. Describe it in both guides, `docs/case/README.md` and `README.pt-BR.md`. Say so if nobody has printed it yet.
4. Tell the user to update the files on MakerWorld and the 3D Builds page. Neither follows the repository.

## Keep these in step

A change to what a button does also touches the job names in `web/keys.cpp`, the translations in `web/site/lang-*.js`, the button table in `README.md` and the button lists in `SETUP.md`.

Run `bash test/simulate.sh .pio/screens` and look at the captures in all six languages. `buttonDrops` checks the labels and their way out, `carousel` the menu and `wifiTest` the Wi-Fi shortcut. Then [build the browser simulator](web/README.md) and run `web/test.cjs`, which presses both buttons on every kind of screen and compares the job names.

## Tell people what changed

Before installing an update, the badge lists what changed since its own version. The text comes from `news/news-en.txt` and its five translations, which go out with every release.

- Add an entry for the version about to be released, at the top of all six files, when a change is visible to someone using the badge. The [release workflow](.github/workflows/release.yml) explains how the number follows from the commits. Until it goes out, extend that entry instead of adding another.
- Write one to four lines, the most useful first. Each is one short sentence about what a person can now do or see, without internal names. `whatsNew` fails if a line is too wide or the files disagree.
- Leave out fixes nobody would notice. A release without an entry still shows the changes of the versions before it.
