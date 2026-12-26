# Gotinha Direta assembly guide

Print a drop-shaped replacement for the white case on the **Waveshare ESP32-S3-ePaper-1.54 V2 without touch**. Everything inside the white case moves to the drop, so there is nothing else to buy. The rear 2 × 6 GPIO header sits flush with the back.

[Turn it, open it and take it apart in 3D](https://raphaelbs.github.io/tintinha/simulator.html#3d) · [Ready to print on MakerWorld](https://makerworld.com/en/models/3900538-gotinha-case-for-waveshare-esp32-s3-epaper-1-54#profileId-4525606) · [All parts in one 3MF](gotinha.3mf) · [STL files](stl/) · [Other backs](optional/) · [Fit tests](fit-test/) · [Guia em português](README.pt-BR.md)

![Front and back of the black drop. The name tintinha is engraved above the display and Rabisco, the little bird, hangs from his branch on the pocket clip](images/case.jpg)

<p align="center">
  <img src="../badge-photo.jpg" width="38%" alt="Front of the printed badge on a wooden desk, with its display on">
  <img src="images/photo-back.jpg" width="38%" alt="Back of the printed badge, with Rabisco on the pocket clip and the GPIO header flush with the cover">
</p>

**Printed and assembled (R3.3).** The photos show the version with the pocket clip. It was designed against the [Waveshare mechanical drawing](https://docs.waveshare.com/ESP32-S3-ePaper-1.54/Resources-And-Documents). Printers differ, so test your print before carrying the badge. The touch model has a different display stack.

## What you reuse

| From the white case | Qty | Where it goes |
| --- | ---: | --- |
| Board and display, in one piece | 1 | Against the front window, USB-C at the bottom |
| Speaker, 15 × 11 × 4.5 mm frame | 1 | Between the guides behind the tip of the drop |
| Battery, 502535, 3.7 V 400 mAh | 1 | Between the GPIO header and the buttons |
| Green insulating sheet | 1 | Between the board and the battery |
| Brass standoff, 3 mm across flats, 7 mm body and 4 mm stud | 2 | Upper board holes, by the speaker |
| Pointed screw, about 2 mm outside diameter and 4 mm below the head | 2 | Lower board holes, by USB-C |
| Short machine screw, about 3.5 mm head diameter | 2 | Through the clip into the brass, or through cover 02B |

![Exploded view from top to bottom showing the scarf, front shell with both plugs and buttons, board and display, standoffs, screws and speaker, green sheet, battery, cover, clip and short screws](images/parts.jpg)

## What you print

**Start with [gotinha.3mf](gotinha.3mf),** a Bambu Studio project for the A1 mini. The first three plates are the case, one for each material:

| Plate | What is on it |
| --- | --- |
| 1. Black | Front shell, back cover and pocket clip |
| 2. Orange | Scarf and both buttons, with their black drops |
| 3. Black TPU | Both plugs |
| 4. Other backs | Covers 02B and 02C and the plain clip |
| 5. Snug buttons | The same buttons with less play |
| 6. Fit tests | The three samples |

**Printing TPU with a 0.6 mm nozzle?** Use [gotinha-tpu-0.6.3mf](gotinha-tpu-0.6.3mf) instead of plate 3. It has both plugs twice, a USB-C strap thick enough for two lines and slow settings. Nobody has printed it yet. Check in the preview that this strap shows two lines side by side.

Pick your own filaments and printer before slicing. The STL files below work in any slicer.

The STL files have the same parts, one of each and in a single color. Open them in millimeters at 100% scale and keep their orientation. The design assumes a 0.4 mm nozzle.

| Part | Suggested material | Notes |
| --- | --- | --- |
| [01 Front shell](stl/01-front-shell.stl) | Black PETG | The name is engraved 0.40 mm deep in the face on the bed |
| [02 Back cover](stl/02-back-cover.stl) | Black PETG | Four side springs take up the play between your two prints |
| [03 Pocket clip](stl/03-pocket-clip.stl) | Black PETG | The screw bar is Rabisco's branch. He hangs upside down until you turn the badge over |
| [04 Scarf](stl/04-scarf.stl) | Orange PETG or colored PLA | Smooth face down, both pins up |
| [05 Plic (BOOT)](stl/05-Plic.stl) | Orange and black PETG | A falling drop, closer to the card slot |
| [06 Ploc (PWR)](stl/06-Ploc.stl) | Orange and black PETG | The drop landing in water, closer to USB-C |
| [07 USB-C plug](stl/07-USB-C-plug-TPU.stl) | Black TPU | Optional. Its strap bends sideways inside the shell |
| [08 microSD plug](stl/08-microSD-plug-TPU.stl) | Black TPU | Optional. Its strap goes in straight |

In the slicer preview, check that the letters, the bird and the four slots beside the cover springs stay open. PLA is fine for a first fit test. It is more brittle than PETG in the springs, the clip and the screw holes.

**Parts from an older case do not fit.** Print 01, 02 and 03 together.

**The buttons with symbols and the wall behind the speaker are new.** They have only been checked in the CAD model. The photos show R3.3, where two thin clips held the speaker. They broke, so the front shell now has a full wall there. Every other part fits both front shells.

**The symbols are a second color.** In the 3MF, each button is one piece with an orange and a black part. Only the first three layers have both colors, and the symbol ends up level with the button. In the STL files the symbol is engraved 0.6 mm deep, for a single color.

**Print the buttons with their symbols on the bed**, without supports, at 0.2 mm layers. If a button comes loose, add a brim. They have 0.28 mm of vertical play in the opening. If they still rattle, try the snug pair on plate 5, with 0.16 mm. It also comes as STL files for [Plic](optional/05-Plic-snug.stl) and [Ploc](optional/06-Ploc-snug.stl). Both pairs fit an R3.3 front shell you already printed.

**Prefer a smooth back?** Replace 02 and 03 with [02B, held by the two short screws](optional/02B-screw-on-cover.stl), or [02C, a snap-fit cover without screws](optional/02C-snap-fit-cover.stl). Both have the bird and fit the same front shell. There is also a [plain clip](optional/03-plain-clip.stl) without the drawing.

![Three backs side by side. The pocket clip, the screw-on cover and the snap-fit cover](images/covers.jpg)

The body measures **42.47 × 69.69 × 15.18 mm**, or 43.35 × 69.69 × 20.60 mm with the scarf and the clip.

## Test the fit first

- **Cover.** Print the [front](fit-test/front-shell-sample.stl) and [cover](fit-test/back-cover-sample.stl) samples in the material and profile you will use for the case. Lift the cut edge of the cover about 2 mm, set both teeth in their openings and slide it 1.1 mm toward USB-C. Lower it and feel the springs touch both sides.
- **USB-C strap.** Print the [port sample](fit-test/USB-C-port-sample.stl) with [part 07](stl/07-USB-C-plug-TPU.stl). How well TPU bends in that space has not been tested.

## Check your battery

**This case only fits with the battery between the GPIO header and the buttons, and its cable around the outside of the header.** The slot is 24.4 mm wide in the board model. The cell is nominally 25 mm. It has to drop in without force. Stop if it is tight, creased or holding a button down.

The cell used as a reference is 4.75 mm thick, or 5.30 mm with covered double-sided tape. That leaves 1.06 mm below the cover. Keep any tape at least 1 mm from the lower end of the cell so the teeth of the cover can pass.

## Move the board and speaker

Power off, unplug USB-C and remove the microSD card. Disconnect the battery by its plug as soon as you can reach it. Keep tools away from the battery pouch. Stop if it is stuck, swollen or damaged. See [iFixit's device safety guidance](https://www.ifixit.com/Info/Device_Safety).

1. **Bend the USB-C strap into the empty shell.** Pass the end of the strap through the slot inside the port, then lay it toward the center in the gap below the display. Do this before the board goes in. The plug pulls out about 7 mm before the strap stops it.

   <img src="images/usb-strap.svg" width="560" alt="Front section of the lower shell. The strap enters beside the USB-C port and turns left into the gap below the display">

2. **Insert the buttons from inside.** Leave the wide flanges inside. Hold Plic and Ploc outward as you lower the board.
3. **Seat the board by its edges.** Face the display toward the window with USB-C at the bottom. Looking from the back, GPIO is on the right. All four board holes should sit flat on the posts. Check that the buttons spring back. Keep pressure off the glass.
4. **Fasten the board.** Put the brass standoffs at the top and the pointed screws at the bottom. Alternate sides and tighten by hand just until seated. The board must be in place before the 4 mm threads go in, or they may bottom out.
5. **Seat the speaker.** Point the 15 × 11 mm sound face toward the tip of the drop and the wires toward SPK. Slide the frame from behind, between the guides and the wall. Two small ribs on the wall crush a little and hold it against the sound port. The wires leave through the dip in the wall. Leave the diaphragm clear.

<p>
  <img src="images/hardware.jpg" width="56%" alt="Rear view of the board in the shell with brass standoffs above, the speaker between them and pointed screws by USB-C below">
  <img src="images/photo-inside.jpg" width="33%" alt="The same step in a real case, with the battery still outside">
</p>

## Close the case

1. **Lay the green sheet over the board,** following its cutouts.
2. **Seat the battery** between the GPIO header and the buttons, with its leads at the top. Run the cable around the outside of the header, between it and the wall, down to BAT. Connect the speaker to SPK. Connect the battery last.
3. **Fit the cover.** Raise the end by the speaker and set both teeth in the openings beside USB-C. Slide the cover about 1.1 mm toward USB-C, then lower the top. The four springs rub against the sides as it closes.
4. **Fit the clip.** Aim the arm toward USB-C. Pass both feet through the cover, over the standoffs. Start both short screws, then alternate sides until the bar sits flat.
5. **Finish the front.** Press both scarf pins into the holes below the display, knot on the left. Push the microSD strap through its slot and close both plugs.

<p>
  <img src="images/inside.jpg" width="56%" alt="Open back. The battery sits between the GPIO header and the buttons, with its cable around the outside of the header">
  <img src="images/photo-battery.jpg" width="33%" alt="The same step in a real case, beside the cover and the clip">
</p>

<p>
  <img src="images/lid.jpg" width="56%" alt="The cover, the clip and the two short screws above the open case">
</p>

**The cover must close without touching the battery or trapping a wire.** If it needs force, stop. Never use the screws to pull it shut.

**02B** goes on the same way, and both short screws go directly into the cover. With **02C**, slide the two top tabs under the rim first, then press the edge by USB-C until it clicks. Leave out the two short screws.

Check both buttons, the ports and the sound at low volume. A 1 mm cord passes through the tip of the drop.

## Open it again

Power off and unplug the badge.

- **02 and 02B.** Remove both short screws, and the clip if you have one. Raise the end by the speaker and slide the cover toward the tip until the teeth clear the rim.
- **02C.** Slide the tab beside USB-C toward the tip with a fingernail and lift the bottom edge. Then slide the cover toward USB-C to free the top tabs.

Try the clip on the fabric you will use, over a soft surface, before trusting it. Stop if the base rocks or a standoff turns. Clip strength, wear and long-term fit have not been measured.
