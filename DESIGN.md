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
  key-leader: "#718eaa"
  switch-off: "#798996"
  live: "#246149"
  live-background: "#e2f5ea"
  dark-page: "#131a21"
  dark-surface: "#18222b"
  dark-ink: "#e8eef3"
  dark-muted: "#a5b4c1"
  dark-line: "#35434f"
  dark-blue: "#8bb8f2"
  dark-sky: "#2f4357"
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
    fontSize: ".86rem"
    fontWeight: 800
    lineHeight: 1
rounded:
  shortcut: "6px"
  segment: "8px"
  control: "10px"
  tool: "12px"
  dialog: "20px"
  switch: "30px"
  key: "11px"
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
    textColor: "{colors.ink}"
    backgroundColor: "{colors.white}"
    typography: "{typography.key}"
    rounded: "{rounded.key}"
    height: "44px"
  boot:
    textColor: "{colors.ink}"
    backgroundColor: "{colors.white}"
    typography: "{typography.key}"
    rounded: "{rounded.key}"
    height: "44px"
  dialog:
    rounded: "{rounded.dialog}"
    padding: "28px"
    width: "min(420px, 94vw)"
---

# Design System: Tintinha simulator

## Overview

**Creative North Star**

One-bit ink on a daylight sky

The black [Gotinha Direta](docs/case/) shell has the name engraved above the live screen, an orange scarf below it and two orange keys along its right edge. A faint dot grid sits behind it. The firmware draws the character, lettering and timeline inside the screen.

Rabisco, the little bird, keeps Tintinha company in most of the drawings and on the pocket clip. He is a round white outline with a dot eye, a short beak and an upturned tail. Three short dashes beside his head mean that he is singing. In 3D he keeps the ink outline and stands a little over half as tall as the badge. Show him from the side, where the tail and the beak make him readable, and never let him or his song cover her display.

The white editor puts the time, playback controls and meeting list together. The clock uses the largest numerals on the page so people can compare it with the next event on the badge.

**Key Characteristics**

- A square pixel display inside a taller case.
- A falling drop on Plic (BOOT) above a drop landing in water on Ploc (PWR), the same on the screen, the site and the printed keys.
- Tabular numerals and thin dividers in the editor.

## Colors

### Primary

**Ink** carries headings, the clock, primary actions and selected controls. **Blue** marks keyboard focus, checked switches, active sound and hover on text navigation.

### Secondary

**Sky** covers the badge area. Place a 1px **grid** dot every 18px in both directions. Use **ink** on white for both button labels. A pressed label turns **accent** orange. Meeting markers cycle through **accent**, **meeting-blue** and **meeting-green** in list order.

### Neutral

**White** fills the header, editor and tools. Use **line** for borders, **muted** for supporting text and **light** for hover on standard controls. The green Live label and its pale background identify the most recent scan.

**Dark colors.** Follow the system setting. The sky turns slate blue so the black case still stands out, and white surfaces turn near-black. Selected segments and primary actions switch to pale fills with dark text. Orange, the meeting markers and the display itself stay the same. Every color comes from a token at the top of the stylesheet.

**The Display Rule.** Keep the canvas at 200 × 200 pixels. Scale it with pixelated rendering. Ideal shows the original black and white pixels with square corners. E-paper simulates residual ink between deep charcoal and pale grey-green.

## Typography

Use Tiny5 for the wordmark in the header, plus startup messages on the screen. Figtree carries the editor, keyboard hints and physical key labels. Use tabular numerals for times, durations and frame counts.

The clock scales with viewport width. Section headings and panel titles step down to the body size. Compact controls use the smaller label size, while help text uses extra line spacing. The header wordmark shrinks to 1.74rem at 560px and below.

## Layout

On desktop the editor takes `clamp(418px, 36vw, 540px)` on the right. The badge stays centered between the tools and footer on the left. Keep the header at 72px, reducing it to 60px on short desktops and narrow screens. Editor sections share a horizontal inset. Use 10px between controls in a row and 7px in playback.

At 840px and below, place the badge above the editor. Keep the stage visible while inspecting frames. Hide keyboard hints when the footer is narrow. Landscape screens at least 568px wide and up to 520px tall return to two columns with a 48px header.

## Elevation & Depth

The transparent CAD render contains the shell highlights. A soft shadow follows the silhouette. The bezel shades the edge of the simulated paper. Zoom removes the outer case and keeps the two keys within reach.

Keep editor rows flat. Use a small shadow for stage tools (`0 2px 5px #41638814`) and keyboard hints (`0 1px 2px #29456747`). Dialogs cast a broader shadow (`0 20px 42px #213c5433`) over a translucent backdrop.

## Shapes

The 3∶4 case render represents a 54 × 72 mm projection. Align the square canvas with the 27 mm opening at (11.25, 26) mm. Plic and Ploc sit 45.7 and 56.2 mm down from the top. Form controls have a 1px border and 10px corners. Use 12px corners on the tool group and 8px on its segments.

## Components

**Badge keys.** Connect each cap to its label with a line. The label pairs the fixed name and its symbol with the job a tap has on the current screen. The continuous touch target covers all three and is at least 44px tall. Pressing a key swaps in the corresponding recessed cap and moves its label toward the shell. With motion enabled the press takes 30ms and the release takes 100ms. Reduced motion skips the transitions and the simulated refresh flash.

**Display tools.** Fill the selected E-paper or Ideal segment with ink. Keep sound and zoom as separate square buttons with accessible names.

**Scenario and playback.** Pair the 46px preset selector with a square reset button. Place the editable clock above Play, speed and time jumps. Use a dark fill for Play and dialog confirmations. Standard buttons have a white fill and a 42px minimum height.

**Tabs and meetings.** Mark the selected tab with heavier text and a 3px underline. Make the entire meeting row editable. Keep the marker, title, timing and pencil together. Truncate long titles and allow timing to wrap.

**Device and Frames.** Show a white thumb on each switch. Move it 18px when checked. Use ink for the range controls. Live stays fully opaque at the latest scan and becomes Go live during inspection. Other disabled buttons use 46% opacity.

**3D badge.** The badge opens as a model with the live canvas on its display. The flat render stands in while it loads, and stays without WebGL. Plic and Ploc keep their labels in both. On the model a line ties each label to its button, moves with it and turns into dashes when the button is out of sight. Keep the Closed, Open, Exploded and What you reuse segments below the badge, with one line of text above them. Part names sit just outside the silhouette, next to their part. An **accent** dot marks what you print and a **meeting-green** dot marks what you reuse. A selected part turns **blue** in the model, its label and the Case list. Reduced motion jumps between views and opens What you reuse on the parts instead of playing the swap.

**Start page.** One stage fills the page and the badge fills the stage. Tintinha speaks in a pixel balloon set in Tiny5, one short line at a time, in the first person. The sky, the sun or moon and a large Tiny5 clock tell the time of day, and the light on the badge follows them. Keep text out of cards. Yellow is for the sun, so **accent** orange stays with her buttons, her scarf and the points you can touch. Back is always at the lower left. Scene controls and the progress strip appear only during the day. Below 1000px the clock, the balloon and the badge stack. The page and the simulator share their colors in `theme.css`.

**Wi-Fi page.** The badge serves this page to a phone without internet, from `src/portal.cpp`. Everything is inline: the system font, the pixel wordmark and the badge's own drawings as one-bit images. A script turns the form into steps, one question each, without loading anything: the network, its password and, on a badge without one, the calendar link. A drop fills for each step. Back sits at the top, away from the keyboard, and keeps what was typed. Tintinha asks for the network or the city in her balloon, looks ill when something is wrong and swings once the form is sent. Networks are plain rows. The selected one fills its drop with **accent** and takes the pale blue. At 390 × 420, what a keyboard leaves, the password and its button both fit. The one button on the page is **accent** with **ink** text. Pixel corners are four shadows, so they never cut off the focus ring. In the dark the drawing turns light. Without scripts all the steps show at once, and the page must still work at 320px. [test/portal.cjs](test/portal.cjs) walks through it.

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
