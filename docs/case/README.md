# Gotinha Direta R2 assembly guide

Print a drop-shaped replacement for the white case on the **Waveshare ESP32-S3-ePaper-1.54 V2 without touch**. Move the board and display together. Keep the speaker, battery, green insulating sheet and six fasteners. The USB-C port and rear 2 × 6 GPIO header stay accessible.

[Illustrated guide (PDF, six pages)](assembly-guide.pdf) · [Six printable STLs](stl/) · [Fit test and clip-free covers](optional/) · [Try the buttons in the simulator](https://raphaelbs.github.io/tintinha/)

[Guia de montagem em português (PDF)](assembly-guide-pt-BR.pdf) · [Como encaixar as duas tampas](images/covers-pt-BR.png)

![Front and back of the black drop-shaped shell with an orange scarf, two side buttons and a T-shaped clip beside the exposed GPIO header](images/case.jpg)

**This is a fit-test prototype.** The geometry has been checked digitally against the [Waveshare mechanical drawing](https://docs.waveshare.com/ESP32-S3-ePaper-1.54/Resources-And-Documents). Test your print before carrying the badge. The touch model has a different display stack.

## Choose the parts

**Already have an R2 case?** [Download both revised covers (ZIP)](r2-covers.zip?raw=true) and print just one. Keep the front shell. Use [02 with the existing clip](stl/02-back-cover.stl) or [02C without a clip or cover screws](optional/02C-snap-fit-cover.stl). The covers go in from opposite ends. [Page 6 of the illustrated guide](assembly-guide.pdf#page=6) shows both motions.

<p align="center">
  <img src="images/covers.jpg" width="620" alt="Inside faces with the USB-C edge at the bottom. On the left, cover 02 has two large holes and a fixed hook. On the right, 02C has two top tabs and a tapered spring along the bottom.">
</p>

For the clip version, print **one of each** of the six files below. Open them in millimeters at 100% scale. Each STL is already oriented for printing with a flat face on the bed. The design assumes a 0.4 mm nozzle. Check the bridges over USB-C, the card slot, the speaker channel and the screw recesses in your slicer. Preview the underside of the lower catch at 2.0–2.3 mm above the bed. Check that the slot on 02C is clear from the first layer.

| Part | Suggested material | Where it goes |
| --- | --- | --- |
| [01 Front shell](stl/01-front-shell.stl) | Black PETG | Display window, board mounts and speaker springs |
| [02 Back cover](stl/02-back-cover.stl) | Black PETG | Fixed lower hook and two holes for the clip feet |
| [03 Pocket clip](stl/03-pocket-clip.stl) | Black PETG | Both feet pass through the cover |
| [04 Smooth scarf](stl/04-scarf.stl) | Orange PETG or colored PLA | Below the screen, knot on the left |
| [05 Bip (BOOT)](stl/05-BOOT-one-dot.stl) | Orange PETG | One dot, closer to the card slot |
| [06 Pop (PWR)](stl/06-PWR-two-dots.stl) | Orange PETG | Two dots, closer to USB-C |

**Upgrading from R1?** Reprint parts 01–03 together. The scarf and buttons still fit. Leave out printed spacers 07 and 08. The original green sheet goes between the board and the cell.

**Replacing just the scarf?** Print [part 04](stl/04-scarf.stl) with the smooth face down and both pins up. The new outline measures 31.84 × 9.13 mm and stands 1.04 mm above the shell. Removing the five grooves gives the first layer a single continuous surface. The pins fit the existing holes in both R1 and R2.

![At the same scale, the original grooved scarf on the left and the wider, smooth scarf on the right](images/scarf.jpg)

**Prefer a smooth back?** Replace both 02 and 03 with either [02B, screw-on](optional/02B-screw-on-cover.stl) or [02C, snap-fit](optional/02C-snap-fit-cover.stl). Both use the same shell and four board fasteners. The snap-fit cover leaves the two short screws unused.

![Exploded view from left to right showing the shell, screen and board, hardware, green sheet, battery, cover, clip and two short screws](images/parts.jpg)

## Check the fit before assembly

The assembled case measures **45.85 × 70.70 × 22.72 mm** with the scarf and clip. The body alone is 17.30 mm thick. The speaker mount is sized for a 15 × 11 × 4.5 mm frame. The drawing uses a 25 × 35 × 5 mm battery as a reference. Check the actual pack, wrapping, protection circuit and wire exits. Capacity alone does not tell you whether a cell fits.

Try the cover on the empty R2 shell. On 02, the fixed hook is 3.23 mm wide and fits the existing 3.81 mm opening. On 02C, the arm angles about 1.7° toward USB-C as printed. Check that it returns on its own. If it sticks, inspect the slot and underside of the catch for burrs. Avoid bending it by hand.

The [optional test print](optional/speaker-and-screw-fit-test.stl) reproduces the speaker guides, spring fingers and pilot holes. It already includes the board's 1 mm thickness. Test the standoffs beside the speaker and the pointed screws on the two projecting tabs. Stop if a fastener binds, splits the plastic or turns freely. Remove all hardware from the test print before assembly.

<p align="center">
  <img src="images/fit-test.jpg" width="49%" alt="Test print with two brass standoffs above the speaker guides and pointed screws above the projecting tabs">
  <img src="images/hardware.jpg" width="44%" alt="Rear view of the board with brass standoffs above and pointed screws by USB-C below">
</p>

| Hardware from the white case | Qty | Position |
| --- | ---: | --- |
| Brass standoff, 3 mm across flats, 7 mm body and 4 mm stud | 2 | Upper board holes by the speaker |
| Pointed screw, about 2 mm outside diameter and 4 mm below the head | 2 | Lower board holes by USB-C |
| Machine screw, about 3.5 mm head diameter and 2.5–3 mm below the head | 2 | Through the clip into the brass, or through cover 02B |

## Move the board and speaker

Power off, unplug USB-C and remove the microSD card. Disconnect the battery by its plug as soon as it is accessible. Keep tools away from the battery pouch. Stop if it is stuck, swollen or damaged. See [iFixit's device safety guidance](https://www.ifixit.com/Info/Device_Safety).

1. **Insert the buttons from inside.** Leave the wide flanges inside. Hold Bip and Pop outward as you lower the board.
2. **Seat the board by its edges.** Face the display toward the window with USB-C at the bottom. Looking from the back, GPIO is on the right. All four board holes should sit flat on the posts. Check that the buttons spring back. Keep pressure off the glass.
3. **Fasten the board.** Install the brass standoffs at the top, sockets facing you, and the pointed screws at the bottom. Alternate sides and tighten by hand just until seated. In the front shell, the board must be in place before inserting the 4 mm threads or they may bottom out.
4. **Seat the speaker.** Point the 15 × 11 mm sound face toward the tip of the drop and the wire tab toward SPK. Slide the frame into the guides from behind. The two spring fingers hold the rigid frame against the sound port. Leave the diaphragm clear. Stop if the speaker rattles or a spring cracks.

<p align="center">
  <img src="images/speaker.jpg" width="52%" alt="Speaker frame between the upper guides with two spring fingers below it and leads running to SPK on the right">
  <img src="images/inside.jpg" width="40%" alt="Battery on the green sheet with leads running beside the GPIO header to the lower BAT socket">
</p>

## Close the case

1. **Try the cover without the battery first.** The edges should sit flush before the screws go in. Remove the cover and lay the original green insulator flat over the board, following its cutouts.
2. **Route the wires.** Connect the speaker to SPK above GPIO. Seat the battery on the sheet. With its leads at the top, run them between the pack and GPIO to BAT below the header. Connect the battery last. Keep wires out of the latch, screws and rim.
3. **Fit one cover.** Use the row below that matches your print. Keep all four board fasteners in place.

| Cover | First edge | How to close it |
| --- | --- | --- |
| **02 with clip** | Bottom, by USB-C | Raise the end with the holes about 10 mm. Set the fixed hook in the opening and slide the cover about 1.1 mm toward USB-C. Lower the top. Both holes should line up with the brass standoffs. Install the clip as shown below. |
| **02C snap-fit** | Top, by the speaker | Raise the bottom about 5 mm. Slide both top tabs about 1.6 mm toward the tip of the drop. Press the bottom edge beside the two grooves. The ramp guides the catch past the rim. Leave out the two short screws. |
| **02B screw-on** | Both together | Slide the three-groove tab toward the tip, lower the cover straight down and release the tab. Put both short screws directly into the recessed seats. |

**For 02, secure the clip before use.** Aim the arm toward USB-C. Slide both feet through the cover onto the brass standoffs, 28 mm apart. Start both short screws with a slim screwdriver. Alternate sides until the crossbar sits flat. The feet keep the cover from sliding out of the hook. [Page 4 of the guide](assembly-guide.pdf#page=4) shows how each foot sits on the brass.

**Stop if the battery shifts, the lid bows or a wire gets trapped.** The cover must close without pressing on the cell. Never use the screws to pull it shut.

![Both short screws line up with the feet of the clip and the two holes in the cover](images/clip.jpg)

**Finish the front.** Facing the display, align both scarf pins with the holes below the screen, knot on the left. Press gently over each pin. Check both buttons, the ports and the sound at low volume.

## Open the case and test the clip

Power off and unplug the badge. Support the shell by its edges.

- **02 with clip, smooth bottom edge.** Remove both short screws and lift the clip straight off. Raise the cover by the two holes and slide it toward the tip of the drop. Lift the bottom only after the fixed hook clears the rim.
- **02C snap-fit, two grooves.** Slide the tab toward the tip with a fingernail. As soon as the catch clears, lift the bottom and release the tab. Slide the cover toward USB-C to release both top tabs.
- **02B screw-on, three grooves.** Remove the screws, slide the tab toward the tip and lift the bottom. If your earlier R2 clip cover has three grooves, remove the clip first, then release the tab the same way.

<p align="center">
  <img src="images/latch.jpg" width="480" alt="Two grooves mark the release tab on 02C. Push it up toward the tip of the drop, away from USB-C.">
</p>

Test the clip and cover off the shell first, with the two standoffs behind the cover. Use a secured dummy load equivalent to the badge weight over a soft surface. Try the intended fabric. Only the arm should flex. Stop if the base rocks, a standoff turns or the cover lifts. Avoid prying on the case with the clip.

## How the lower catches hold

The rigid hook on 02 sits 0.80 mm under the shell lip. On 02C the spring arm has a rounded root and tapers toward the catch. The length to the catch center dropped from 17.25 to 14.42 mm. A stop limits travel. The catch returns to its unloaded position with 0.77 mm of overlap in the nominal model. A flat shoulder holds the cover closed without relying on continuous spring pressure.

A linear elastic comparison of the old and new latch designs estimated **2.2 times the stiffness when retracting the catch** under the same idealized material and support conditions. Pull-off force, wear and long-term fit still need physical testing.

The spring design follows [Covestro’s snap-fit guide](https://solutions.covestro.com/-/media/covestro/solution-center/brands/downloads/imported/1557218421.pdf?hash=AB964D6EB2C3236FECF0219293FD51EE&rev=b4b83aa8d076433da76c1005d49cc9f8) and [Protolabs Network’s 3D printing recommendations](https://www.hubs.com/knowledge-base/how-design-snap-fit-joints-3d-printing/). The [BASF design manual](https://productdesignonline.com/wp-content/uploads/2019/08/Snap-Fit-Design-Manual.pdf#page=20) explains the effect of sustained deflection on retention.
