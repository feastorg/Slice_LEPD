# Design notes

Why the circuit has the values it has, and which published guidance I checked it against on
2026-12-27. I did not keep the links I read when I first drew the board, so this is a new list.
**Calculated** and **simulated** are marked; nothing here has been measured yet.
Reference designators are channel 1; the other channels have the same values. How to use the board is in
the [main README](../README.md).

LEPD turns light into a current and the current into a voltage: a constant-current sink drives each LED,
and a transimpedance amplifier reads each photodiode. It has to serve both bright light straight through a
sample and faint scattered light.

## Parts it is drawn for

| Part | Why this one |
| --- | --- |
| LED: [Inolux INL-5AMIR15][inl], 880 nm | Pioreactor uses it and [names it on their forum][piopart], also why they measure near 900 nm and not at 600 nm |
| Photodiode: [ams OSRAM SFH 213 FA][sfh], daylight filter | from the same thread; 0.65 A/W near the LED's wavelength, 11 pF |
| Sense resistor RS1: 15.0 Ω, 1 %, 0.5 W, 1210 (Fojan FRC1210F15R0TS) | sets the full scale; 68 mW in it at 67.5 mA |
| Connectors: [Molex PicoBlade 53048-0210][molex], 1.25 mm, 2 pin | small, with a friction lock |

## LED current sink

**Chosen:** PWM (0 to 5 V, 31.4 kHz) → R1 3.3 kΩ / R3 825 Ω with C5 + C35 10.22 µF → U2 (MCP6242) →
R15 10 kΩ → gate of Q2 (BSS806N); RS1 15.0 Ω in the source; R52 10 kΩ from the source to U2's inverting
input, C36 2.2 nF from U2's output to the same input.

- **Current:** I = V(DAC) / RS1. 1.000 V / 15.0 Ω = 66.7 mA, 67.5 mA with the 16.4 mV that R9 adds
  (calculated). The INL-5AMIR15 allows 100 mA and 160 mW at 25 °C (data sheet V1.0, page 2); it takes
  about 137 mW at 67.5 mA and 2.03 V, its typical voltage there (curve on page 3).
- **Path:** +5 V → LED → Q2 → RS1 → ground. D8, a DF2S6.8MFS on the LED's cathode, takes static discharge
  from the cable.
- **Stability:** R15 keeps the gate capacitance off U2's output, C36 closes a fast path around Q2, and
  R52 brings in the DC feedback. All three belong together (TI [SBOA327A][sboa327], design notes 2 and 3;
  TI [TIDUEB7][tidueb7], section 2.4). C36 is far above TI's 10 pF starting value on purpose: TI wants
  the LED on within microseconds, I want a slow loop. Simulated with the makers' own models, Microchip's
  MCP6241 (it covers the MCP6242) and Infineon's BSS806N, at 5 and 67 mA, 0 to 85 °C:

  | | Phase margin | Bandwidth |
  | --- | --- | --- |
  | Outer loop, through Q2 and RS1 | 86° or more | 4 to 7 kHz |
  | At U2's own input | 67° or more | 0.4 to 0.5 MHz |
  | The same without C36, 27 °C | 18° to 21° | 0.14 to 0.3 MHz |

  Microchip's model is not in this repo. [`led_loop.cir`](../hardware/sim/led_loop.cir), which `check.py`
  runs, has a stand-in made from the data sheet and gives nearly the same at 27 °C: 87° to 88° and 4.3 to
  6.7 kHz in the outer loop, 70° and 0.51 MHz at U2's input.

  TI warns of ringing above 100 pF. A simulated step of the set point does not overshoot; the bench must
  confirm it.
- **Offset:** U2 may be off by 5 mV, 0.33 mA. TIDUEB7, section 2.2, asks for an input at least ten times
  the offset. At duty 11, the lowest that the firmware drives, the input is 59 mV (calculated).
- **Off means off:** with that offset, zero input could still light the LED. So the comparator U3 (LM339B)
  compares the set point with 32.9 mV (R5 64.9 kΩ, R6 430 Ω). Below it, U3 pulls the base of Q1 (BC857) low
  through R13 10 kΩ, and Q1 shorts the LED. Above it, R11 1 kΩ pulls U3's output up and Q1 is off. R9 200 kΩ
  adds hysteresis: on above 3.2 % duty, off again below 1.7 % (calculated). It is not an over-current
  protection.
- **Set point:** 660 Ω × 10.22 µF is 6.7 ms (24 Hz). It follows the +5 V, and so does the light.
- **What is constant is the current, not the light:** the LED still drifts with its temperature, see
  [Light, flicker and drift](#light-flicker-and-drift).

## Photodiode and bias

**Chosen:** SFH 213 FA between the summing node (cathode) and TIA_BIAS (anode), so at 0 V. The bias is
3.33 V from U5 through R41 1 kΩ / R43 15 Ω with C18 10 µF: 49.3 mV.

- **Zero bias, not reverse bias:** dark current then adds no offset. Reverse bias buys speed, which I do
  not need (TI [SBOA061][sboa061], page 2; Microchip [AN951][an951], "Example Circuit"). The amplifier
  holds the diode near 0 V, which also keeps it linear (Hamamatsu [KSPD9001E04][kspd], sections 2-1
  and 2-2).
- **Why above ground:** an output cannot reach 0 V on a single supply, so TI lifts it with a divider
  (TI [TIDU535][tidu535], sections 2 and 2.5; TI [SBOA220B][sboa220]). TI takes 100 mV, I take 49 mV.
  The TLV9142's gain is specified from 100 mV above the rail, its unloaded output reaches within 10 mV
  (TI [SBOSAM4A][tlv9142], section 5.7). In the dark the output carries no DC load. Even a gain of only
  60 dB there would shift zero by 3 nA, constant, and the dark reading removes it (calculated). So
  I keep 49 mV: 100 mV would gain nothing I could measure and cost 1 % of the full scale. It would take
  30.9 Ω for R43 and R44.
- **Bias filter:** 14.8 Ω with 10.1 µF is 1.07 kHz; TI's example has 580 Hz. U9 measures against the
  bias, so what is left on it drops out.

## Transimpedance amplifier

**Chosen:** U6 (TLV9142) with R45 15 kΩ and C17 10 nF C0G.

- **Gain:** R45 = output span / largest current (SBOA220B, step 1). (5.0 − 0.049) V / 15.0 kΩ = 330 µA.
  The notes ask for the largest resistor possible (AN951, step 4), within the bandwidth you need (SBOA061,
  page 1). Straight-through light sets the limit here. For faint light only, 1.5 MΩ fits the same pads.
- **Bandwidth:** 1 / (2π × 15 kΩ × 10 nF) = 1.06 kHz; 10.6 Hz with 1.5 MΩ.
- **Is 10 nF too much?** No. The least that keeps it stable, from equation 5 of TI [SBOA055A][sboa055], is
  0.11 nF with the bare photodiode and 0.36 nF with 1 nF of cable (calculated). More costs only bandwidth.
  By SBOA220B, step 3, the op amp needs 1.2 kHz of gain bandwidth with 1 nF of cable; it
  has 110 kHz.
- **What does limit it:** with 10 nF, U6 runs at unity gain and sees the cable as a load on its output.
  Hamamatsu warns of such loads (KSPD9001E04, section 3-1). Simulated with TI's model
  ([`tia_loop.cir`](../hardware/sim/tia_loop.cir); 200 pF and 3 nF with the same deck):

  | Photodiode and cable | 40 pF | 200 pF | 1 nF | 3 nF |
  | --- | --- | --- | --- | --- |
  | Phase margin | 53° | 52° | 47° | 40° |

  Against figure 5-4 of the TLV9142 data sheet the model is 2° to 6° too kind from 75 pF up.
- **Error at zero:** offset 1 mV / 15 kΩ = 67 nA at most; drift 0.65 µV/°C = 0.04 nA/°C typical; bias
  current 10 pA, nothing. The dark reading removes the first.
- **Noise:** R45 gives 16 nV/√Hz, U6 50 nV/√Hz and 3.4 µV peak to peak below 10 Hz, which is 0.23 nA.
  All of it is under one step of U9, 0.52 nA (method: TI [SBOA060][sboa060]). A quieter op amp would
  gain nothing at 15 kΩ.
- **With 1.5 MΩ** one step is 0.005 nA, but do not count on it. D12, the ESD diode on the input, is
  specified only as 0.5 µA at most at 5 V (Toshiba DF2S6.8MFS data sheet), and its leakage grows with
  temperature. Take D12 and D14 off for that use, clean the board, and shield the photodiode.

## Filters and ADS1115 (U9)

**Chosen:** R63 1 kΩ and C43 10 nF from the output to TIA_BIAS; U9 reads the difference.

- **Aliasing:** U9's digital filter lets noise near 250 kHz through. The data sheet starts from a cutoff
  at 1 to 10 times the data rate (TI [SBAS444E][ads1115], section 9.1.5). Mine is 15.9 kHz, because C17
  already cuts at 1.06 kHz: together 71 dB at 250 kHz (calculated).
- **Why 1 kΩ:** for fast delta-sigma converters TI advises 100 Ω at most (TI [SPRPEO2][sprpeo2],
  slide 42). With 100 Ω, U6 is left with 13° of phase margin (simulated). The price is a reading 0.14 % low
  in the two narrowest ranges, where U9's input is 710 kΩ, and 0.005 to 0.04 % in the others (calculated).
  Firmware can correct it.
- **A0 and A1:** R47 10 kΩ with C23 100 nF, 160 Hz, for a coarse check only.

## Supply, ground and layout

- U5, U6 and U9 run from their own 5 V regulator (U7), the LED drivers from the buck converter. Analog and
  digital ground join at one point (NT2). Each supply pin has 100 nF (SBOSAM4A, section 7.4.1).
- Summing node: about 16 mm of track (channel 1; 12 mm on channel 2) on the front, no via, no LED cathode
  or bus track within 11 mm. The nearest copper beside it is the bias and analog ground, at most 49 mV away,
  and U6's own output, whose leakage only adds in parallel to R45. The analog 5 V comes within 1.9 mm on
  channel 2 and 2.2 mm on channel 1. C33, which carries it too, lies closer in plan, but on the back, behind
  1.6 mm of board. At 15 kΩ it takes less than about 10 GΩ to the 5 V to move U9 by one step, so I drew no
  guard ring. With 1.5 MΩ, 1 TΩ is enough: clean the board.
- TI removes the ground plane under this node (TIDU535, section 5.1). I kept it: a few pF mean nothing
  beside 10 nF, and the plane shields.
- The connector has no shield pin. SBOA061, page 3, and KSPD9001E04, section 3-2, want the detector
  shielded. Keep the cable short, twist the pair, and shade and enclose the photodiode.

## Light, flicker and drift

- **Steady room light:** subtract a reading with the LED off. The set point settles in about 50 ms, so
  LED-on and LED-off readings can alternate about twice a second (calculated). Rejecting light at
  kilohertz would need a faster set point: other hardware.
- **Lamp flicker** (AN951, "Fluorescent Lamp", shows it at 120 Hz): dark subtraction does not remove it.
  U9 averages over each conversion of 125 ms, so light that flickers fully at 100 or 120 Hz moves a
  reading by at most about 3 % (calculated), and averaging several readings makes that smaller. But no
  averaging repairs a reading whose peaks went over the end of U9's range. That can happen near the upper
  limit, and at any brightness with short pulses, as from a dimmed LED lamp. So shade the sample.
- **LED temperature:** the LED loses about 0.5 % per °C (INL-5AMIR15 data sheet, page 4). The remedy is a
  second photodiode that watches the LED, and the ratio of the two; Pioreactor does the same
  ([blog 9][pio9]). The board can: PD2 is that channel. It also cancels changes of the +5 V.

## Where it comes from

I started from Pioreactor's optical density reader, from the three drawings that this repository held until
this change.

- **From there:** the LED and the photodiode, the idea of a constant-current LED and a transimpedance
  amplifier, the comparator that shorts the LED at a low set point, and the values of my first version:
  1.5 MΩ with 10 nF, 1 kΩ and 15 Ω for the bias, 10 Ω as the sense resistor.
- **Mine:** 15 kΩ in place of 1.5 MΩ; U9 and its filters; the photodiode turned round, so that the output
  rises with light; 15.0 Ω and a 1.000 V set point, to keep the LED inside its limits; R52 and C36; a slower
  set-point filter; the TLV9142; and separate supplies for the LEDs and the amplifiers.

Pioreactor's later [eye-spy][eyespy] board is published: 3.01 MΩ with 10 nF, no bias, 49.9 Ω and 1 µF into an
ADS1114. It is made for faint light only. The earlier version of these notes, with its notebook and the
drawings, is in the history before this change.

## Sources

| Document | Good for |
| --- | --- |
| TI [SBOA220B][sboa220], Photodiode Amplifier Circuit, May 2024 | the same circuit in three pages: gain, capacitor, bias |
| TI [TIDU535][tidu535], 1 MHz Single-Supply Photodiode Amplifier, Nov 2014 | the long version, with an SFH 213, layout and measurements |
| TI [SBOA055A][sboa055], Compensate Transimpedance Amplifiers Intuitively, Mar 2005 | the smallest stable feedback capacitor |
| TI [SBOA061][sboa061], Designing Photodiode Amplifier Circuits with OPA128, Jan 1994 | zero bias, resistor size, leakage, shielding |
| TI [SBOA060][sboa060], Noise Analysis of FET Transimpedance Amplifiers, Feb 1994 | the noise sum |
| Microchip [AN951][an951] (DS00951A), Amplifying High-Impedance Sensors, 2004 | four design steps, lamp flicker measured |
| Hamamatsu [KSPD9001E04][kspd], Si photodiodes, Dec 2025 | how the photodiode behaves, cable load, shielding |
| TI [SBAS444E][ads1115], ADS1115 data sheet, Dec 2024 | input impedance, noise, filter |
| TI [SPRPEO2][sprpeo2], Driving SAR and Delta-Sigma ADC Inputs, 2026 | gain error from the filter resistor |
| TI [SBOSAM4A][tlv9142], TLV9142 data sheet, Jun 2026 | swing, offset, phase margin against load |
| TI [SBOA327A][sboa327], V-I converter with MOSFET, Aug 2021 | the LED sink in short |
| TI [TIDUEB7][tidueb7], IR LED Driver for Photoelectric Measurement, Aug 2018 | how to size its three compensation parts |

[sboa220]: https://www.ti.com/lit/pdf/sboa220
[tidu535]: https://www.ti.com/lit/pdf/tidu535
[sboa055]: https://www.ti.com/lit/pdf/sboa055
[sboa061]: https://www.ti.com/lit/pdf/sboa061
[sboa060]: https://www.ti.com/lit/pdf/sboa060
[an951]: https://ww1.microchip.com/downloads/en/AppNotes/00951a.pdf
[kspd]: https://www.hamamatsu.com/content/dam/hamamatsu-photonics/sites/documents/99_SALES_LIBRARY/ssd/si_pd_kspd9001e.pdf
[ads1115]: https://www.ti.com/lit/pdf/sbas444
[sprpeo2]: https://www.ti.com/lit/pdf/sprpeo2
[tlv9142]: https://www.ti.com/lit/gpn/tlv9142
[sboa327]: https://www.ti.com/lit/pdf/sboa327
[tidueb7]: https://www.ti.com/lit/pdf/tidueb7
[inl]: https://www.inolux-corp.com/datasheet/IR/Emitter/5mm%20Lamp/INL-5AMIR15_V1.0.pdf
[sfh]: https://ams-osram.com/products/photodetectors/photodiodes/osram-radial-t1-34-sfh-213-fa
[molex]: https://www.molex.com/en-us/products/part-detail/530480210
[piopart]: https://forum.pioreactor.com/t/od600-or-900-what-is-the-part-number-for-the-ir-led-and-photodiode/375
[pio9]: https://pioreactor.com/blogs/pioreactor/pioreactor-development-blog-9
[eyespy]: https://github.com/Pioreactor/hardware/tree/764fff0882b052dd36573099488f5bdb9970ef23/eye-spy
