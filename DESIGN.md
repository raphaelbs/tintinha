---
name: Tintinha simulator
description: A one-bit e-paper badge on a pale blue grid beside a white scenario editor.
colors:
  ink: "#1c2733"
  muted: "#576776"
  line: "#d8dfe5"
  light: "#f1f5f8"
  white: "#ffffff"
  blue: "#275fa7"
  sky: "#e3effa"
  grid: "#b8d0e5"
  accent: "#ff783b"
  meeting-blue: "#5786d1"
  meeting-green: "#48a086"
  power: "#2c3134"
  boot: "#ff6c2a"
  boot-label: "#351803"
  switch-off: "#798996"
  live: "#246149"
  live-background: "#e2f5ea"
typography:
  wordmark:
    fontFamily: "Tiny5, monospace"
    fontSize: "2.15rem"
    fontWeight: 400
    lineHeight: 1
  clock:
    fontFamily: "Figtree, sans-serif"
    fontSize: "clamp(2.65rem, 3.4vw, 3.45rem)"
    fontWeight: 720
    lineHeight: 1.06
    letterSpacing: "-.038em"
  heading:
    fontFamily: "Figtree, sans-serif"
    fontSize: "1.45rem"
    fontWeight: 750
    lineHeight: 1.4
    letterSpacing: "-.026em"
  title:
    fontFamily: "Figtree, sans-serif"
    fontSize: "1.1rem"
    fontWeight: 730
    lineHeight: 1.4
    letterSpacing: "-.012em"
  body:
    fontFamily: "Figtree, sans-serif"
    fontSize: "16px"
    fontWeight: 500
    lineHeight: 1.4
  help:
    fontFamily: "Figtree, sans-serif"
    fontSize: ".94rem"
    fontWeight: 500
    lineHeight: 1.52
  control:
    fontFamily: "Figtree, sans-serif"
    fontSize: ".94rem"
    fontWeight: 650
    lineHeight: 1.4
  compact:
    fontFamily: "Figtree, sans-serif"
    fontSize: ".89rem"
    fontWeight: 650
    lineHeight: 1.4
  key:
    fontFamily: "Figtree, sans-serif"
    fontSize: "3.65cqw"
    fontWeight: 790
    lineHeight: 1
    letterSpacing: ".025em"
rounded:
  shortcut: "6px"
  segment: "8px"
  control: "10px"
  tool: "12px"
  dialog: "20px"
  switch: "30px"
  key: "4cqw"
spacing:
  playback: "7px"
  icon: "8px"
  row: "10px"
  control: "14px"
  gap: "clamp(24px, 3vw, 44px)"
components:
  button-primary:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.white}"
    typography: "{typography.control}"
    rounded: "{rounded.control}"
    padding: "0 14px"
  button-secondary:
    backgroundColor: "{colors.white}"
    textColor: "{colors.ink}"
    typography: "{typography.control}"
    rounded: "{rounded.control}"
    padding: "0 14px"
  button-secondary-hover:
    backgroundColor: "{colors.light}"
  display-mode:
    backgroundColor: "{colors.white}"
    rounded: "{rounded.tool}"
    padding: "4px"
  display-mode-selected:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.white}"
    typography: "{typography.compact}"
    rounded: "{rounded.segment}"
  scenario:
    height: "46px"
    backgroundColor: "{colors.white}"
    textColor: "{colors.ink}"
    rounded: "{rounded.control}"
    padding: "0 32px 0 45px"
  tabs:
    textColor: "{colors.muted}"
    padding: "0 0 14px"
  tabs-selected:
    textColor: "{colors.ink}"
  meeting:
    backgroundColor: "{colors.white}"
    textColor: "{colors.ink}"
    rounded: "{rounded.control}"
    padding: "15px 2px"
    width: "100%"
  switch:
    backgroundColor: "{colors.switch-off}"
    width: "42px"
    padding: "3px"
    rounded: "{rounded.switch}"
  switch-checked:
    backgroundColor: "{colors.blue}"
  live:
    backgroundColor: "{colors.live-background}"
    textColor: "{colors.live}"
    rounded: "{rounded.control}"
    typography: "{typography.control}"
  power:
    textColor: "{colors.white}"
    typography: "{typography.key}"
    rounded: "{rounded.key}"
    width: "31cqw"
  boot:
    textColor: "{colors.boot-label}"
    typography: "{typography.key}"
    rounded: "{rounded.key}"
    width: "31cqw"
  dialog:
    rounded: "{rounded.dialog}"
    padding: "28px"
    width: "min(420px, 94vw)"
---

# Design System: Tintinha simulator

## Overview

**Creative North Star**

One-bit ink on a daylight sky

The cream case, recessed screen and two raised keys make the badge easy to recognize and operate. A faint dot grid sits behind it. The firmware draws the character, lettering and timeline inside the screen.

The white editor puts the time, playback controls and meeting list together. The clock uses the largest numerals on the page so people can compare it with the next event on the badge.

**Key Characteristics**

- A square pixel display inside a taller case.
- A charcoal POWER key and an orange BOOT key.
- Tabular numerals and thin dividers in the editor.

## Colors

### Primary

**Ink** carries headings, the clock, primary actions and selected controls. **Blue** marks keyboard focus, checked switches, active sound and hover on text navigation.

### Secondary

**Sky** covers the badge area. Place a 1px **grid** dot every 18px in both directions. The BOOT key shades from light orange to **boot**. Meeting markers cycle through **accent**, **meeting-blue** and **meeting-green** in list order.

### Neutral

**White** fills the header, editor and tools. Use **line** for borders, **muted** for supporting text and **light** for hover on standard controls. The green Live label and its pale background identify the most recent scan.

**The Display Rule.** Keep the canvas at 200 × 200 pixels. Scale it with pixelated rendering. Ideal shows the original black and white pixels with square corners. E-paper simulates residual ink between deep charcoal and pale grey-green.

## Typography

Use Tiny5 for the wordmark on the header and case, plus startup messages on the screen. Figtree carries the editor, keyboard hints and physical key labels. Use tabular numerals for times, durations and frame counts.

The clock scales with viewport width. Section headings and panel titles step down to the body size. Compact controls use the smaller label size, while help text uses extra line spacing. The header wordmark shrinks to 1.74rem at 560px and below.

## Layout

On desktop the editor takes `clamp(418px, 36vw, 540px)` on the right. The badge stays centered between the tools and footer on the left. Keep the header at 72px, reducing it to 60px on short desktops and narrow screens. Editor sections share a horizontal inset. Use 10px between controls in a row and 7px in playback.

At 840px and below, place the badge above the editor. Keep the stage visible while inspecting frames. At 560px and below, hide keyboard hints and retain the Controls icon. Landscape screens up to 520px tall return to two columns so the badge and editor remain visible together.

## Elevation & Depth

Use inset highlights around the case and a soft shadow beneath it. The bezel shades the edge of the simulated paper. Zoom removes the outer case and keeps the two keys within reach.

Keep editor rows flat. Use a small shadow for stage tools (`0 2px 5px #41638814`) and keyboard hints (`0 1px 2px #29456747`). Dialogs cast a broader shadow (`0 20px 42px #213c5433`) over a translucent backdrop.

## Shapes

The case has a 4∶5 aspect ratio. Size its features relative to its width. The square bezel spans 88% of the case with 4% padding on each side. The two keys flank five narrow speaker slots. Form controls have a 1px border and 10px corners. Use 12px corners on the tool group and 8px on its segments.

## Components

**Badge keys.** Pair each uppercase label with its SVG icon. Brighten the key on hover and lower it while pressed. With motion enabled the press takes 30ms and the release takes 100ms. Reduced motion skips the transitions and the simulated refresh flash.

**Display tools.** Fill the selected E-paper or Ideal segment with ink. Keep sound and zoom as separate square buttons with accessible names.

**Scenario and playback.** Pair the 46px preset selector with a square reset button. Place the editable clock above Play, speed and time jumps. Use a dark fill for Play and dialog confirmations. Standard buttons have a white fill and a 42px minimum height.

**Tabs and meetings.** Mark the selected tab with heavier text and a 3px underline. Make the entire meeting row editable. Keep the marker, title, timing and pencil together. Truncate long titles and allow timing to wrap.

**Device and Frames.** Show a white thumb on each switch. Move it 18px when checked. Use ink for the range controls. Live stays fully opaque at the latest scan and becomes Go live during inspection. Other disabled buttons use 46% opacity.

**Dialogs and feedback.** Place labels above fields and align confirmation actions to the right. Use native input validation. Show sync failures as text in the device panel and in a dark status message over the stage.

## Do's and Don'ts

### Do

- **Do** keep both badge keys available when the display is enlarged.
- **Do** show keyboard focus with a 3px blue outline and a 3px offset.
- **Do** use the same captured frame when switching display models.

### Don't

- **Don't** smooth the firmware artwork when scaling the canvas.
- **Don't** assign urgency or availability to the rotating meeting colors.
- **Don't** flash the simulated paper when reduced motion is requested.
