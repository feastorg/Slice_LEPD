// The LED channels' duty rules, in counts of the 8-bit PWM: the drive is
// linear, 66.7 mA at 255 (67.5 mA with the comparator's hysteresis).
#pragma once
#include <stdint.h>

// Below 3.2 % the comparator holds the LED off through the PNP bypass, which
// still leaves it about 1 mA: such a duty is off.
static const uint8_t DUTY_MIN = 9; // 3.5 %; 8 is 3.1 %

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
