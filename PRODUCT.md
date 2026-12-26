# Tintinha simulator

<!-- impeccable:product-schema 1 -->

## Platform

web

## Stack

The public simulator runs the badge firmware as WebAssembly, built with Emscripten. GitHub Pages hosts the static browser client at the repository's project URL.

## Users

Someone curious about Tintinha can try it on a phone without owning the hardware. Badge owners and firmware developers can reproduce transitions and compare behavior before an OTA update.

## Product purpose

Let someone actually press the two buttons and see how the desk badge responds to a meeting, a reminder or a change in the weather. Let a developer isolate a single e-paper refresh.

## Capabilities and constraints

The first visit opens on Tintinha herself, in 3D, with a guided day and her two working buttons. The full simulator is one link away and opens in the morning with a 15-minute meeting approaching. The website follows the language and the light or dark colors of the visitor's system, in the six languages of the badge. A new badge starts in that language too, and its own setting remains configurable. Use fictional events and devices, keep settings in this browser and require no sign-in. Wi-Fi, calendar and OTA requests terminate in local fixtures.

## Brand commitments

Preserve Tintinha's one-bit Quintal drawings and the 200 × 200 firmware display. The calendar appears only during a sync, without changing the scene she is in. It lies on her face while she sleeps. The sleepy version needs a manual one. Keep the physical badge and its two buttons prominent beside the scenario controls on desktop and above them on mobile.

## Product principles

- Use the real firmware for screens, button handling, alerts and timing decisions.
- Make a quick try possible before the visitor has learned the controls.
- Keep the captured framebuffer available independently of the approximate e-paper model.
- Keep website publication independent of firmware distribution.

## Accessibility and inclusion

Support keyboard, mouse, touch and enlargement of the original display. Expose controls in text. Sound is on until someone mutes it, that choice is remembered, and every chime of the guided day also shows up as a word.
