---
title: "Testing"
description: "First power-up and results."
---

# Testing

The board is not built, so nothing has been measured. If a step fails, switch off, do what it says, and
repeat it before you go on. Commands and messages: [README](../README.md#firmware).

- **You need** a Nano with the firmware of `firmware/`, which has not run on a board yet (load it with the
  Nano on the desk; if the upload fails, see Watchdog in the README); a bench supply for 12 V and 1 A; a
  meter; an oscilloscope; 1 kΩ on two clip leads with a switch, the **stop lead**; four INL-5AMIR15 LEDs and
  one SFH 213 FA photodiode, each on a 2-pin PicoBlade cable, with their leads insulated; a phone camera; an
  infrared camera or a thermocouple.
- **What can hurt: your eyes.** The LEDs send infrared, 880 nm, which you cannot see, so you do not blink or
  look away. Point them at white paper or into a box, never look into one from close by, and look for the
  light with the phone camera only. I have no figure for a safe distance.
- **Test the phone first:** point a TV remote at its camera and press a button. If you see no light, try the
  front camera or another phone. **A dark LED on the phone is no proof that it is off:** the voltage across
  its RS resistor is, as long as its cathode wire does not touch ground.
- **Never let an LED's cathode wire (pin 1) touch ground:** the LED then sits across +5V and burns. Neither
  `OFF` nor the e-stop stops that.
- **Ground** is J1 pins 1, 5 and 10. The oscilloscope's ground goes only there. "+5V" is the Nano's 5V pin.
- **"Switch off"** means: send `OFF`, take the USB cable out, then switch the 12 V off. +5V falls under 1 V.
- **If something smokes or gets hot: the 12 V first, at the supply's output switch, then USB.** Both feed
  the LEDs. The e-stop acts only through the firmware: this board has no hardware cut.

## Before power

1. **Look.** Lay the board on something that does not conduct, Nano out. D16, C40 and C41 are empty. U6 is
   soldered by hand: its pin 1 as on the silkscreen, no bridges. J2 to J7: no bridge between the two pins.
2. **Measure,** meter on ohms. A climbing reading can take a minute.

   | Red lead | Black lead | Good | If not |
   | --- | --- | --- | --- |
   | J1 pin 2 (12V) | GND | climbs above 10 kΩ | near 0: a short |
   | +5V (socket, 5V) | GND | climbs above 1 kΩ | near 0: a short near U1, L1 or D1 |
   | U1 pin 1 (back, at `*`), on the pin itself | +5V | under 1 Ω | open: solder it. Without it +5V follows the 12 V |
   | One end of C28, then the other | GND | one end near 0, the other climbs above 1 kΩ | both near 0: the analog 5 V is shorted |
   | Nano socket A2, then A3 | the end of C28 that climbs | 4.6 to 4.8 kΩ | open or near 0: R61, R62 or U9 |
   | Pin 1 (at the mark) of J2, J3, J4 and J5 | GND | above 10 kΩ | near 0: the LED would be on for good. Check Q2, Q4, Q6, Q8 |

## First power

Supply minus to J1 pin 1 ("GND", the end toward the logo), plus to J1 pin 2 ("12V"), **limit 0.2 A**. Check
the polarity at the wire ends first. Pin 3, beside the plus, is the bus clock: 12 V must not touch it. J2 to
J7 are empty.

3. Nano out. Set 6 V and switch on: +5V stays near 0 V. Raise it slowly to 12 V: +5V comes at 7.1 to 8.1 V
   and reads 4.95 to 5.10 V, the analog 5 V across C28 reads 4.85 to 5.15 V, and under 0.05 A flows. Lower
   it: +5V goes at 6.1 to 7.4 V.
   - +5V above 5.2 V: off at once, then check U1's pin 1. +5V missing, or at other voltages: R58, R59, U1
     and L1.
   - Analog 5 V wrong: U7, R49, R50 and R51.

## USB and 12 V together

4. Switch off and put the Nano in, its USB socket over the word "USB". USB in, 12 V off: +5V reads 4.3 to
   4.9 V (calculated), and the LED beside "LED" is red after a second, as the stop line is open.
   Oscilloscope on +5V, single shot, trigger at 5.3 V. Switch the 12 V on: the peak stays under 5.5 V.
   Switch it off, wait 10 s, and repeat with the trigger halfway between the two readings of +5V: it must
   fire, or the first result proves nothing.
   - Above 5.5 V: check R58 and R59, and until then never have USB and 12 V on together. D1 dark: check its
     solder.

## Functions

From here on: 12 V on first, then USB. Serial at 115200, with a line end. Opening the port usually resets
the Nano: the LEDs go off and the ambient goes back to 50 °C. A green status LED means "no stop", not "LEDs
off". The sketch does not use the slot's I2C.

5. **Stop line open,** J2 to J7 empty: once a second `ST estop:1 cap:200 led:0,0,0,0 pd:…` comes, with both
   `pd` values from 8 to 13. `SET 1 50` answers `ERR: ESTOP`.
   Behind it comes `LIGHT uA 1:… 2:…`, both between -0.08 and 0.08, after at most one `wait`. That proves U9,
   the 16-bit converter, and its bus.
   - `LIGHT no converter`: meter on volts, minus on GND, at A2 and A3 of the Nano: 4 V or more on average.
     Low: R61, R62 and U9. High: U9's solder, and C45.
   - `LIGHT` over 0.08 either way: note it, it is U6's offset. Over 0.3: R45, R46 and U6.
   - `estop:0`: check U8 and R57. A `pd` of 0 to 3, or above 20: U5, U6 and their resistors.
6. Switch off. Clip the stop lead, closed, from the Nano's 5V pin through its 1 kΩ to J1 pin 6 ("ESTOP"),
   and check that it touches no other pin: GND is two pins from 5V. Plug one LED into J2: **its cathode is
   at pin 1, the mark.** Switch on: `estop:0`, the status LED is green, and the LED is dark on the phone.
   0 V across RS1.
   - RS1 is not at 0 V, or the LED glows: 12 V off, USB out. Check Q1, Q2 and U2.
7. **Current.** `SET 1 128`: 0.49 to 0.54 V across RS1, about 34 mA (calculated), and the phone shows the
   LED. `SET 1 5` turns it off, and `ST` shows 0. `SET 1 255` answers `ERR: above the cap`. `AMBIENT 25`:
   `OK: cap 255`. `SET 1 255`: 0.97 to 1.06 V, about 67 mA. `OFF`: 0 V.
   - No voltage: the LED is the wrong way round, or its cable. Another voltage: R1, R3, RS1 and U2. More
     than 1.1 V: do not use the channel.
8. **The other channels.** Switch off and plug the LEDs into J3, J4 and J5. Switch on, `AMBIENT 25`, and one
   at a time `SET 2 128`, `OFF`, `SET 3 128`, `OFF`, `SET 4 128`, `OFF`: the same voltage across RS2, RS3
   and RS4, and only that LED lights.
   - The wrong LED lights: the plugs are swapped, or a bridge at U2, U3 or U4.
9. **Photodiodes.** Switch off. The SFH 213 FA into J6: **its anode is at pin 1, the other way round from
   the LEDs.** Switch on. Covered, `LIGHT` 1 is as in step 5. Point the LED straight at it from 5 cm,
   in the box, `SET 1 50`: `LIGHT` 1 goes to about 30 (calculated; an LED that is not aimed gives much less),
   and `pd` rises by three counts for each µA. Come nearer until it says `too bright`: the last number before
   it is at most 273. Then point both at white paper: `LIGHT` shows a small value that follows the
   duty, and `pd` barely moves. Switch off, and do the same in J7 with `LIGHT` 2 and the second `pd`.
   - `LIGHT` is about -2.5 and `pd` falls to 0 to 3 in light: the photodiode is the wrong way round. Neither
     moves at 2 cm: the cable, the aim, R45 or R46, or U6. `too bright` from paper: R45 or R46 is 1.5 MΩ,
     not 15 kΩ. The other `LIGHT` value moves: the plugs are swapped. `pd` moves and `LIGHT` does not: R63,
     R64, C43, C44 and U9.

## E-stop

10. **Pressed:** `SET 1 128`, then open the stop lead: the LED goes dark, 0 V across RS1, the status LED is
    red, and `led:` is all 0. **Released:** close it and wait 10 s: green, and the LED stays dark until a
    new `SET`.
    - It stays lit, or comes back by itself: 12 V off, USB out, and do not use the board. Only the firmware
      cuts the LEDs, so check U8, R60 and D2.
11. **Without USB:** `SET 1 128`, then take the USB cable out. The LED stays on, as there is no link
    timeout. Open the stop lead: it goes dark.
12. **On a Loaf** with its e-stop wired and no other Slice in it. Switch off, take the supply wires and the
    stop lead off. Seat the Slice with the Loaf off and its stop pressed. Loaf on, then USB: red. Release:
    green. `SET 1 128`, press: dark, and it stays dark when you release. USB out **first**, then the Loaf
    off.

## At its limits

13. **Heat.** Back on the bench: everything off, the supply on J1 as under First power, its polarity checked
    with the meter again, stop lead clipped on again as in step 6, all four LEDs plugged in and pointed into
    the box, limit 0.5 A. `AMBIENT 25`, and all four at 255: about 1.0 V across each of RS1 to RS4, and the
    supply shows 0.15 to 0.2 A (calculated). 30 minutes, or until nothing rises by more than 1 °C in 5
    minutes. **`OFF` at 90 °C on Q2, Q4, Q6, Q8, RS1 to RS4 or U1,** which is my limit.
    - The room must be under 38 °C, the firmware's limit for 255. The LEDs lose light as they warm: that is
      normal.
    - In both cases switch off, and take the stop lead off again.

**A board that passes this page is still not ready for** a measurement (compare a cloudy and a clear sample
first), LEDs of another type, an ambient above 38 °C at full duty, or a use where the LEDs must go off when
the firmware hangs: its watchdog has not been tested.

## Results

| What | Expected | Read | Date |
| --- | --- | --- | --- |
| Board number, sketch commit, instruments | | | |
| 3: +5V comes, reads, goes | 7.1 to 8.1 V, 4.95 to 5.10 V, 6.1 to 7.4 V | | |
| 3: analog 5 V | 4.85 to 5.15 V | | |
| 4: peak on +5V | under 5.5 V | | |
| 5: `pd` with nothing plugged in | 8 to 13, both | | |
| 5: `LIGHT` with nothing plugged in | -0.08 to 0.08, both | | |
| 7 and 8: RS1 to RS4 at 128 | 0.49 to 0.54 V | | |
| 7: RS1 at 255 | 0.97 to 1.06 V | | |
| 9: `LIGHT` with the LED at 5 cm, duty 50, both | about 30 | | |
| 9: `pd` at the same time, above dark | three times that | | |
| 13: Q2, Q4, Q6, Q8, RS1 to RS4, U1 | under 90 °C | | |
| 6, 9, 10, 11 and 12: as written | yes | | |
