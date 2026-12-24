// The LED channels' duty rules, in counts of the 8-bit PWM. While an LED is on
// its current is 66.4 mA x duty / 255 + 1.1 mA, 67.5 mA at 255: the 1.1 mA come
// from the comparator's hysteresis resistor.
#pragma once
#include <stdint.h>

// The comparator holds the LED off below 3.2 %, or 32.9 mV. Its offset, up to
// 5.5 mV, and the 1 % resistors can move that to 39.1 mV. 11 counts give at least
// 42 mV, 10 may give 38: a duty below 11 could stay dark, so it is off.
static const uint8_t DUTY_MIN = 11;

inline uint8_t dutyFloor(uint8_t duty)
{
    return duty < DUTY_MIN ? 0 : duty;
}

// The highest duty for an INL-5AMIR15 at an ambient temperature. Its data
// sheet (V1.0, page 3) derates the forward current from 100 mA at 30 °C to
// 10 mA at 85 °C. I derate its 160 mW limit the same way, which is the
// stricter of the two: full scale is 137 mW, at the typical forward voltage.
// Power falls faster than current, so scaling the duty by the power ratio
// stays under the limit. Above 80 °C, the top of its operating range, and for
// NAN, the LEDs stay off.
inline uint8_t dutyCap(float ambientC)
{
    if (!(ambientC <= 80.0f))
        return 0;
    if (ambientC <= 30.0f)
        return 255;
    const float duty = 255.0f * (160.0f / 137.0f) * (1.0f - 0.9f * (ambientC - 30.0f) / 55.0f);
    return duty >= 255.0f ? 255 : (uint8_t)duty;
}
