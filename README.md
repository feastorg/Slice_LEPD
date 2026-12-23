# LED-Photodiode Photometer (LEPD)

LEPD measures optical density: it drives up to four LEDs at a set
constant current and reads two photodiodes through transimpedance
amplifiers. Each LED channel turns a filtered Nano PWM signal into a
current set point for a BSS806 MOSFET with a 15.0 Ω sense resistor
(MCP6242 loop, LM339 comparator and BC858 bypass); each photodiode feeds
a TIA into a Nano analog input. The parts it was drawn for are the
INL-5AMIR15 IR LED and the SFH 213 FA photodiode; the circuit is
described in [`documentation/README.md`](documentation/README.md).

**Board:** S, 70 × 100 mm · **MCU:** Arduino Nano ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders, fab outputs and case](https://feastorg.github.io/hardware/Slice_LEPD/)

## Connections

Six Molex PicoBlade headers (53048-0210, 1.25 mm, 2 pin) on the right-hand
edge, all fitted. Each cable needs a 2-way PicoBlade crimp housing and its
crimp terminals. Top to bottom:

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

Wired this way, light raises the TIA output from 49 mV by 1.5 V per µA of
photocurrent; A0 (J6) and A1 (J7) reach 5 V at about 3.3 µA. A photodiode
fitted the other way round drives the output to the bottom rail (about 12 mV).

### LED outputs (J2-J5)

Each channel sinks up to 1.000 V / 15.0 Ω = 66.7 mA at 100 % duty (67.5 mA with R9's 13 mV of
comparator hysteresis), 0.27 A for all four. The INL-5AMIR15's absolute maximum is 100 mA DC at
25 °C (Pd 160 mW), derated linearly from 30 °C to about 10 mA at 85 °C (datasheet V1.0, page 3):
67.5 mA is within the curve up to about 50 °C ambient. Its typical forward-voltage curve
(1.26 V at 10 mA, 1.47 V at 20 mA, about 2.15 V at 80 mA, 2.29 V at 100 mA) gives about 2.03 V
at 67.5 mA: 137 mW in the LED, and about 2.0 V across Q2 at full scale.

## Nano pin map

| Pin | Net | Purpose |
| --- | --- | --- |
| D2 | (E-stop) | E-stop input, LOW = stop: bus E_STOP through R56 (1k), 100k pull-down R57 |
| D3 | INT | bus INT |
| D4 | SYNC | bus SYNC |
| D5 | LED | WS2812B status LED |
| D6 | PWM1 | LED channel 1 current set point (J2) |
| D9 | PWM2 | LED channel 2 current set point (J3) |
| D10 | PWM3 | LED channel 3 current set point (J4) |
| D11 | PWM4 | LED channel 4 current set point (J5) |
| A0 | PD1 | photodiode 1 TIA output (J6) |
| A1 | PD2 | photodiode 2 TIA output (J7) |
| A4 / A5 | I2C_DAT / I2C_CLK | bus I2C |

## Status

- Built: not yet built. The silkscreen title reads
  `BREAD Slice / Photometer / SLC_LEPD / G3 r1 11-2026`.
- Soldered by hand: the Nano (A1), the WS2812B-4020 (D1), the bus socket (J1) and
  the PicoBlade headers (J2-J7). U2-U6, Q1-Q8 and D8-D15 are also marked `hand`:
  they have no JLC part number yet.
- Not fitted: D16, C40 and C41, which would feed the Nano's VIN from +12V. The
  Nano runs from the buck's +5V.
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
- Tested: no bench records yet. The front end is checked in simulation
  only: `python3 hardware/sim/check.py` from the repo root, with
  `kicad-cli` and `ngspice` on PATH.
- Known issues:
  [#2](https://github.com/feastorg/Slice_LEPD/issues/2) (firmware: LED
  duty cap, low-duty off, 31 kHz PWM, and the bench checks still owed),
  [#7](https://github.com/feastorg/Slice_LEPD/issues/7) (core v1
  follow-ups: the 0603 parts move to 0805 lands in a later revision).

## Use

Firmware: none yet (`firmware/` holds a placeholder;
[#2](https://github.com/feastorg/Slice_LEPD/issues/2) lists what it must
do). A sketch must read the e-stop (D2 on a Nano) with no internal
pull-up, as
[Slice firmware](https://github.com/feastorg/bread-infra/blob/main/spec/slice/firmware.md#e-stop-input)
requires of a G3 board.
