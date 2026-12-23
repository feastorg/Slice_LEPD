// The duty rules and the clock.
#include <math.h>
#include "check.h"
#include "led_clock.h"
#include "led_duty.h"

int main()
{
    CHECK(DUTY_MIN / 255.0 >= 0.032 && (DUTY_MIN - 1) / 255.0 < 0.032);
    CHECK(dutyFloor(0) == 0 && dutyFloor(8) == 0);
    CHECK(dutyFloor(9) == 9 && dutyFloor(255) == 255);

    CHECK(dutyCap(-40) == 255 && dutyCap(25) == 255 && dutyCap(38) == 255);
    CHECK(dutyCap(40) < 255); // full scale is good to about 39 °C
    CHECK(dutyCap(50) == 200);
    CHECK(dutyCap(80) > 0 && dutyCap(80.5f) == 0 && dutyCap(125) == 0);
    CHECK(dutyCap(NAN) == 0);

    // Against the data sheet: the current line, and the power at the typical
    // forward voltage (its curve, as the README reads it).
    const double I[] = {0, 10, 20, 67.5, 80, 100}, V[] = {1.26, 1.26, 1.47, 2.03, 2.15, 2.29};
    int last = 255;
    for (double t = -40; t <= 80; t += 0.5)
    {
        const int d = dutyCap(t);
        const double k = t <= 30 ? 1 : 1 - 0.9 * (t - 30) / 55, i = 67.5 * d / 255;
        int s = 0;
        while (I[s + 1] < i)
            s++;
        const double v = V[s] + (V[s + 1] - V[s]) * (i - I[s]) / (I[s + 1] - I[s]);
        CHECK(i <= 100 * k);
        CHECK(i * v <= 160 * k + 0.1);
        CHECK(d <= last);
        last = d;
    }

    // An hour of overflows, 510 clocks each, as millis() sees them.
    LedClock clock;
    const uint32_t start = 0xFFFFFF00; // and across its wrap
    clock.begin(start);
    double coreMs = 0;
    uint32_t now = start;
    const long overflows = 3600L * 16000000 / 510;
    for (long i = 0; i < overflows; i += 40)
    {
        coreMs += 40 * 1.024;
        now = clock.update(start + (uint32_t)(uint64_t)coreMs);
    }
    CHECK(fabs((double)(uint32_t)(now - start) - 3600000.0) < 5);
    return checkReport("test_duty");
}
