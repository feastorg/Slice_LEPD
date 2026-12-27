# LED-Photodiode Photometer (LEPD)

LEPD measures the light a sample scatters and the light that goes straight
through it, without a change on the board: it drives up to four LEDs at a set
constant current and reads two photodiodes through transimpedance amplifiers
(TIAs) with a 16-bit converter: see [Range](#range). The sketch in `firmware/`
prints both currents in µA. Each LED channel turns a filtered Nano PWM signal into a
current set point for a BSS806 MOSFET with a 15.0 Ω sense resistor
(MCP6242 loop, LM339 comparator and BC857 bypass); each photodiode feeds
a TIA, whose output goes to the ADS1115 converter (U9) and to a Nano analog input. The parts it was drawn for are the
INL-5AMIR15 IR LED and the SFH 213 FA photodiode; why each part has its value, and the
sources, are in the [design notes](documentation/README.md).

**Board:** S, 70 × 100 mm · **MCU:** Arduino Nano ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders, fab outputs and case](https://feastorg.github.io/hardware/Slice_LEPD/)

## Connections

Six Molex PicoBlade headers (53048-0210, 1.25 mm, 2 pin) on the right-hand
edge, all fitted. Each cable needs a 2-way PicoBlade crimp housing and its
crimp terminals. The silkscreen marks pin 1 with a small corner beside each
header, and the note between J5 and J7 says which pin is the anode (A) and which
the cathode (K): **the photodiodes are the other way round from the LEDs.** Keep the
photodiode cables short and twist the two wires: the headers have no pin for a shield. Top
to bottom:

| Ref | Label on the board | What it carries |
| --- | --- | --- |
| J2 | LED1 | LED channel 1: pin 1 LED cathode (current sink), pin 2 +5V (anode) |
| J3 | LED2 | LED channel 2: pin 1 cathode, pin 2 +5V |
| J4 | LED3 | LED channel 3: pin 1 cathode, pin 2 +5V |
| J5 | LED4 | LED channel 4: pin 1 cathode, pin 2 +5V |
| J7 | PD2 | photodiode 2, to A1: pin 1 anode, pin 2 cathode |
| J6 | PD1 | photodiode 1, to A0: pin 1 anode, pin 2 cathode |

### Photodiode connectors (J6, J7)

| Pin | Photodiode | Goes to |
| --- | --- | --- |
| 1 | anode (A) | TIA bias, 49 mV (R38 / R40) |
| 2 | cathode (K) | TIA summing node (R37 / R39) |

Wired this way, light raises the TIA output from 49 mV by 15 mV per µA of
photocurrent, up to 5 V at about 330 µA. U9 measures each output against its own
bias, so it reads 15 mV per µA from zero. A0 (J6) and A1 (J7) see the output itself. A photodiode
fitted the other way round drives the output to the bottom rail (about 12 mV).
Swapping an LED's plug with a photodiode's does no damage. A reversed LED sees 5 V,
which is the INL-5AMIR15's limit.

**An unplugged photodiode looks like a dark one.** With J6 or J7 open no current flows:
`pd` stays at 10 counts (8 to 13 with the tolerances or on USB power), and U9 reads
0 ± 1 mV. The sketch cannot tell the two apart. Before a measurement, point the LED
straight at the photodiode, a few centimetres away, turn it on, and check that its `LIGHT`
value (1 is J6, 2 is J7) rises well above that. If it does not, check
both the LED and the photodiode plugs.

**A shorted cable** drives the output to one end: `LIGHT` says `too bright`, or reads about
-2 to -4 µA, and `pd` reads about 1020, or 0 to 3, whatever the light.

### Range

Full scale is 330 µA, which for an SFH 213 FA is about 3.7 mW/cm² (90 µA at
1 mW/cm², typical). Two converters see it. All figures are calculated; how much light
your vials give has to be measured.

| | U9 (ADS1115), for every measurement | A0 and A1 (`pd`), a coarse check |
| --- | --- | --- |
| One step | 0.5 nA in the ±0.256 V range, 13 nA in the ±6.144 V range | 0.33 µA |
| Largest current | 17 µA in the ±0.256 V range, 330 µA in the ±6.144 V range | 330 µA |
| Zero | 0, ± 67 nA from U6's offset: subtract the dark value | 10 counts |
| Bandwidth | 1 kHz before U9; U9 averages over each conversion, 125 ms at 8 per second | about 160 Hz |

- **The sketch** uses each range only up to half, which leaves room for the peaks of
  flickering light: 0.5 nA a step up to 8.5 µA, and 8 nA from 68 µA up.
- **Scattered light:** U9 in its ±0.256 V range. This range and ±0.512 V read 0.14 % low, the
  wider ones 0.04 % or less.
- **Straight through the sample:** U9 in a wider range. An INL-5AMIR15 aimed at the
  photodiode saturates it nearer than about 3.3 cm at full duty, and nearer than about
  0.8 cm at the lowest duty, 11 (12 mW/sr at 20 mA, typical, and in proportion to the
  current, through clear air). Lower the duty or move the photodiode.
- **Too bright:** the sketch gives no number above 273 µA with the 12 V on, the end of U9's
  ±4.096 V range. On USB alone the amplifier ends earlier, so the limit falls to about
  220 µA: U9 measures the amplifier's bias, which follows its supply, before and after each
  bright value. The sketch says `too bright` instead: lower the duty or move the photodiode.
  That makes the distances above about a tenth longer. A supply that dips for under
  about 0.4 s can still give a value that is too low. So can flickering light, from half the
  limit up: see [Taking a reading](#taking-a-reading).
- **Saturated `pd`:** a value of 1023, and anything from about 970 up, as the amplifier's own 5 V
  can sit a little under the Nano's. U9's reading then stops near 4.95 V.
- **Only faint light?** R45 and R46 can go back to 1.5 MΩ (1 %, 0603, on the same pads):
  full scale is then 3.3 µA, a step of U9 0.005 nA on paper, and the bandwidth 10.6 Hz.
  Straight-through light then saturates at every duty. The sketch counts with 15 kΩ: its
  `LIGHT` is then 100 times too high.

U9 has its own two-wire bus in software, on A2 (clock) and A3 (data): address 72 (0x48),
4.7 kΩ pull-ups to the analog 5 V. A sketch may only pull these pins low or let them go;
it never drives them high and never switches their pull-ups on. U9's ALERT pin is not wired.

With 1.5 MΩ, do not count on the 0.005 nA step: the ESD diodes D12 and D14 may leak more, and so
may a dirty board. For such light leave them off, clean the board and shield the photodiode
([design notes](documentation/README.md#transimpedance-amplifier)).

### Taking a reading

- **Shade the sample** from room light. The board passes lamp flicker at 120 Hz almost
  whole, and each `pd` value is a single sample. `LIGHT` averages over 15 periods of it.
- **Subtract the dark value.** Read with the LEDs off, and take that from the
  reading with the LED on.
- **Leave the LED on until `LIGHT` stops moving, some minutes, and do not change the duty.** The
  LED loses light as it warms: 0.5 % per °C (INL-5AMIR15 datasheet, page 4), so about 18 % at
  duty 200 and 25 % at 255. I estimate that from its power rating; it is not measured. The
  falling light then looks like a change in the sample. The electronics settle in 100 ms.
- **Compare readings only at the same duty and room temperature,** which counts 0.5 % per °C
  as well. Better still, let the second photodiode look at the LED, dimmed so that it does not
  saturate, and use the ratio of the two.
- **If lamp light gets in, average several readings,** but only against the even flicker of mains
  lamps. Short pulses, as from a dimmed LED lamp, read far too low, and no averaging repairs that.
  U9's clock is only good to 10 %, so one reading can keep up to about 3 % of a 100 or 120 Hz
  flicker, and subtracting the dark value does not remove it.
- **The LED's current follows the +5V.** If that moves by 1 %, so does the light: 0.004 in
  optical density. U9 has its own reference and shows it as light. The remedy is the ratio
  to the second photodiode. The sketch does not correct for it: it cannot know whether the
  light comes from an LED of this board, and the Nano's 1.1 V reference moves in
  steps of 0.4 %, so it would add noise of its own.
- **Do not measure on USB power alone.** The analog supply then drops to about
  3.8 V, so the output saturates early, at about 250 µA, and `pd` stops short of 1023. `LIGHT`
  stays right up to its lower limit, but the LEDs are weaker.

### LED outputs (J2-J5)

Each channel sinks up to 67.5 mA at 100 % duty, 0.27 A for all four. While an LED is on, its
current is **66.4 mA × duty / 255 + 1.1 mA**, so do not divide a reading by the duty. The first part
is about 1.000 V / 15.0 Ω, the second comes from the comparator's hysteresis resistor R9. The
INL-5AMIR15's absolute maximum is 100 mA DC at
25 °C (Pd 160 mW), derated linearly from 30 °C to about 10 mA at 85 °C (datasheet V1.0, page 3):
67.5 mA is within the curve up to about 50 °C ambient. Its typical forward-voltage curve
(1.26 V at 10 mA, 1.47 V at 20 mA, about 2.15 V at 80 mA, 2.29 V at 100 mA) gives about 2.03 V
at 67.5 mA: 137 mW in the LED, and about 2.0 V across Q2 at full scale.

**Insulate both LED leads.** Pin 2 is +5V at all times. If the cathode wire (pin 1)
touches ground, the LED sits straight across +5V, at about 1 A by my estimate, and
burns. Neither `OFF` nor the e-stop can stop that: they act on the current sink,
which the short goes around.

An LED with a forward voltage up to about 3.8 V still gets the full 67.5 mA. The
duty cap in the firmware is worked out for the INL-5AMIR15 only. For another LED,
check its own current and temperature limits.

## Nano pin map

| Pin | Net | Purpose |
| --- | --- | --- |
| D2 | (E-stop) | E-stop input, LOW = stop: bus E_STOP, R56 (1k), 100k pull-down R57, through the buffer U8 |
| D3 | INT | bus INT |
| D4 | SYNC | bus SYNC |
| D5 | LED | WS2812B status LED |
| D6 | PWM1 | LED channel 1 current set point (J2) |
| D9 | PWM2 | LED channel 2 current set point (J3) |
| D10 | PWM3 | LED channel 3 current set point (J4) |
| D11 | PWM4 | LED channel 4 current set point (J5) |
| A0 | PD1 | photodiode 1 TIA output (J6) |
| A1 | PD2 | photodiode 2 TIA output (J7) |
| A2 | ADC_SCL | clock to U9 (ADS1115), 4.7k pull-up R62 |
| A3 | ADC_SDA | data to and from U9, 4.7k pull-up R61 |
| A4 / A5 | I2C_DAT / I2C_CLK | bus I2C |

## Status

- Built: not yet built. The silkscreen title reads
  `BREAD Slice / Photometer / SLC_LEPD / G3 r1 11-2026`.
- Soldered by hand: the Nano (A1), the WS2812B-4020 (D1), the bus socket (J1) and
  the PicoBlade headers (J2-J7), and the TLV9142 (U6). JLC does stock U6:
  it had 131 of the TLV9142IDR (C46377300) on 2026-12-23.
- J2 to J7 have a wider pad and hole than KiCad's footprint: 0.95 × 1.3 mm with a
  0.55 mm hole, for JLC's 0.18 mm minimum copper ring. Do not update them from the
  library. Try one header in the bare board before soldering: I have not seen Molex's
  drawing, so the pin's size is not confirmed.
- Not fitted: D16, C40 and C41, which would feed the Nano's VIN from +12V. The
  Nano runs from the buck's +5V.
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
- Tested: no bench records yet. Start with the [first power-up](docs/testing.md).
  The front end is checked in simulation only, also that a long cable leaves the amplifiers stable and
  that the LED current loop is:
  `python3 hardware/sim/check.py` from the repo root, with `kicad-cli` and `ngspice` on PATH.
- Known issues:
  [#2](https://github.com/feastorg/Slice_LEPD/issues/2) (the firmware has
  host tests only and has not run on a board; bench checks still owed),
  [#7](https://github.com/feastorg/Slice_LEPD/issues/7) (core v1
  follow-ups: the 0603 parts move to 0805 lands in a later revision).

## Use

### USB and an unpowered Loaf

The 5 V buck starts at about 7.6 V on the bus (8.1 V at most) and stops at about
6.7 V (7.4 V at most), so it stays off while only USB feeds the Slice. USB still puts
about 4 V on the bus of an unpowered Loaf: do not plug USB into a Slice there. Unplug it
before you switch the Loaf off: other Slices may lack this protection.

### Firmware

Firmware: a PlatformIO project in `firmware/`. Build it with `pio run` there;
`make -C test/host` runs its host tests, after `pio pkg install`. It takes one
command per line on serial, 115200 baud, and does not answer on the slot I2C
bus yet, so a Loaf's controller cannot reach it. There is no link timeout: if the
computer or its cable fails, the LEDs stay as they are until the e-stop.

**D2 is the stack's e-stop.** Never make it an output and never switch its pull-up on:
U8 keeps such a sketch from holding the other Slices at run, but this Slice would no
longer see a stop. Do not run example sketches that use pins 2 to 5: D3, D4 and D5 are
INT, SYNC and the status LED.
([Slice firmware](https://github.com/feastorg/bread-infra/blob/main/spec/slice/firmware.md#e-stop-input))

| Command | Does |
| --- | --- |
| `SET <1-4> <0-255>` | LED channel duty: 255 is 67.5 mA (the formula is under [LED outputs](#led-outputs-j2-j5)). Refused above the cap. The reply reminds you to wait until `pd` is steady. |
| `AMBIENT <C>` | The air temperature at the LEDs, which sets the cap. |
| `OFF` | All LEDs off. |

Wait for each reply before the next command, otherwise bytes are lost: the
receive buffer holds 63, and the sketch takes no command while it prints. When
the buffer has been full, the sketch turns the LEDs off, prints
`ERR: OVERRUN, LEDs off`, and drops everything it receives until the line has
been idle for 100 ms. It does that because the lost bytes may have been an `OFF`,
and what is left can join up into a duty or an ambient that was never sent. A
warmer `AMBIENT` may be lost too, so the ambient goes back to the default 50 °C,
or stays if it was warmer. Send `AMBIENT` and the duties again after one.

Every second it prints two lines:

```
ST estop:0 cap:200 led:128,0,0,0 pd:312,10
LIGHT uA 1:98.4417 2:0.0031
```

`ST` has the duties as driven, and the two photodiode inputs A0 and A1 in the Nano's ADC
counts, 0.33 µA each.

- **`LIGHT`** is the current of photodiode 1 (J6) and 2 (J7) in µA, from U9. Each is one
  conversion of 125 ms in the range that fits: no setting is needed. It is at most 0.6 s old, or
  up to 1.5 s if either photodiode is above 137 µA, where each value takes four conversions. The
  last digits are finer than U9, whose step is 0.5 nA up to 8.5 µA and
  8 nA from 68 µA up. R45 and R46 make the value right within about 1 %. Below 17 µA the
  filter in front of U9 takes up to another 0.14 %.
- Instead of a number it says `too bright` above 273 µA, or about 220 µA on USB
  alone, `wait` until there is a first value, and `LIGHT no converter` if U9 does not answer: no analog 5 V, or a fault at R61, R62
  or U9. It tries again every half second. After the 12 V returns it sets U9 up by itself.
- A small negative value is dark. About -2.5 µA in light means the photodiode is the
  wrong way round.

- **Duty cap.** The board has no temperature sensor, so tell it the ambient. It
  assumes 50 °C after a reset, a cap of 200 (about 53 mA). Full scale is allowed
  up to 38 °C; above that the cap follows the INL-5AMIR15's derating line,
  applied to its 160 mW as well as to its current, and above 80 °C the LEDs stay
  off. Channels above a new cap come down to it.
- **Low duty.** 1 to 10 is driven as off, and `ST` shows 0. The comparator holds the LED off
  below 3.2 %, and its tolerance can move that limit up to duty 10: a dark LED would look like
  a clear sample in scattered light, and like a dense one straight through.
- **PWM.** 31.4 kHz on all four channels, which the DAC filters are sized for.
- **E-stop.** While D2 is LOW all four duties are 0 and `SET` answers
  `ERR: ESTOP`. After release the LEDs stay off until a new `SET`. A line begun
  before the release does not count: it answers `ERR: STALE, send it again`. Only an
  `OFF` always counts, however old it is, and at the end of any line, also behind half a
  line that was cut: `SET 1 1OFF` turns all LEDs off. A `SET <1-4> 0` does not. The firmware
  is the only thing that turns the LEDs off: the board has no hardware cut, and a stop
  shorter than a loop pass, up to about 1.7 ms, can be missed. The status
  LED is red during a stop, green otherwise, and blue for the first second.
- **Cut lines.** A line that stops for 5 s before its end is dropped then, with the
  answer `ERR: line cut, send it again`, so half a `SET` cannot light an LED later. An
  `OFF` that waits like that counts then.
- **Watchdog.** A 1 s hardware watchdog resets the Nano if the loop hangs, which
  turns the LEDs off. It works with the "New Bootloader" (optiboot) and with no
  bootloader. With the old one (ATmegaBOOT) the Nano may keep resetting before it
  reaches the firmware, until its power is cycled: I read that in the bootloader's
  source and have not tested it.
