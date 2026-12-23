// Milliseconds while Timer0 runs the 31.4 kHz PWM.
//
// Timer0 also drives the core's millis(), which adds 1.024 ms per overflow. At
// clk/1, phase correct, it overflows every 510 clocks instead of 16384, so
// millis() counts 8192 / 255 times too fast.
#pragma once
#include <stdint.h>

class LedClock
{
public:
    // Starts from the core's millis() at the moment the timer is switched.
    void begin(uint32_t coreMs)
    {
        last_ = ms_ = coreMs;
        rest_ = 0;
    }
    // Call at least once a minute; every loop pass does.
    uint32_t update(uint32_t coreMs)
    {
        rest_ += (coreMs - last_) * 255UL;
        last_ = coreMs;
        ms_ += rest_ >> 13;
        rest_ &= 8191;
        return ms_;
    }

private:
    uint32_t last_ = 0, ms_ = 0, rest_ = 0;
};
