// U9 (ADS1115) as the bus sees it: a step for every change of the two lines. Plain C.
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

struct Ads1115
{
    bool on;           // its supply
    bool absent;       // it does not answer
    double volts[2];   // AIN0 - AIN1 and AIN2 - AIN3
    double bias[2];    // AIN1 and AIN3 against ground
    int conversionMs;  // 125, up to 139 with its clock at the slow end
    bool pulls;        // it holds the data line LOW
    uint16_t config, value;
    unsigned conversions, badSettings;
    // the bus
    bool scl, sda, active, reading, moreWanted, busy;
    int bits, count;
    uint8_t shift, pointer, high;
    double doneAt;
    double sum; // of what it has sampled in this conversion
    int samples;
    bool moment; // it does not average, but takes the end of the conversion: a sharp test of the order
};

static inline void adsPowerOn(struct Ads1115 *a)
{
    a->on = true;
    a->config = 0x8583;
    a->value = 0;
    a->pointer = 0;
    a->pulls = a->active = a->busy = false;
}

static inline double adsRange(const struct Ads1115 *a)
{
    const int pga = a->config >> 9 & 7;
    return pga == 0 ? 6.144 : 4.096 / (1 << ((pga > 5 ? 5 : pga) - 1));
}
static inline double adsInput(const struct Ads1115 *a)
{
    const int mux = a->config >> 12 & 7;
    const double v = mux > 3 ? a->bias[mux == 7] : a->volts[mux == 3], end = adsRange(a);
    return v > end ? end : v < -end ? -end : v;
}
// A conversion averages: call it at even times. What is over the end of the range counts as the end.
static inline void adsSample(struct Ads1115 *a, double ms)
{
    if (!a->busy || ms > a->doneAt)
        return;
    a->sum += adsInput(a);
    a->samples++;
}

static inline void adsConvert(struct Ads1115 *a, double ms)
{
    if (!a->busy || ms < a->doneAt)
        return;
    a->busy = false;
    a->conversions++;
    const int mux = a->config >> 12 & 7;
    if (mux != 0 && mux != 3 && mux != 5 && mux != 7)
        a->badSettings++;
    double v = floor((a->samples && !a->moment ? a->sum / a->samples : adsInput(a)) / adsRange(a) * 32768 + 0.5);
    v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    a->value = (uint16_t)(int16_t)v;
}

static inline uint8_t adsByte(struct Ads1115 *a)
{
    const uint16_t reg = a->pointer == 1 ? (uint16_t)((a->config & 0x7FFF) | (a->busy ? 0 : 0x8000)) : a->pointer ? 0 : a->value;
    return a->count % 2 ? reg & 255 : reg >> 8;
}

static inline void adsWritten(struct Ads1115 *a, double ms)
{
    if (a->count == 1)
        a->pointer = a->shift & 3;
    else if (a->count == 2)
        a->high = a->shift;
    else if (a->count == 3 && a->pointer == 1)
    {
        a->config = a->high << 8 | a->shift;
        if ((a->config & 0x01FF) != 0x0103) // single, 8 a second, comparator off
            a->badSettings++;
        if (a->config & 0x8000 && !a->busy)
        {
            a->busy = true;
            a->sum = a->samples = 0;
            a->doneAt = ms + a->conversionMs;
        }
    }
}

// The lines as they are now, both sides together. a->pulls is its answer.
static inline void adsStep(struct Ads1115 *a, bool scl, bool sda, double ms)
{
    const bool rose = scl && !a->scl, fell = !scl && a->scl, start = scl && a->scl && a->sda && !sda, stop = scl && a->scl && !a->sda && sda;
    a->scl = scl;
    a->sda = sda;
    if (!a->on || a->absent)
        return;
    adsConvert(a, ms);
    if (start)
    {
        a->active = true;
        a->reading = a->pulls = false;
        a->bits = a->count = 0;
    }
    else if (stop)
        a->active = a->pulls = false;
    if (!a->active)
        return;
    if (rose)
    {
        if (a->bits < 8 && !a->reading)
            a->shift = a->shift << 1 | sda;
        if (a->bits == 8 && a->reading && a->count)
            a->moreWanted = !sda;
        a->bits++;
    }
    else if (fell && a->bits == 8) // the ninth clock is next
    {
        a->pulls = false;
        if (a->reading)
            return;
        if (!a->count && a->shift >> 1 != 0x48)
        {
            a->active = false;
            return;
        }
        a->pulls = true;
        if (a->count)
            adsWritten(a, ms);
    }
    else if (fell && a->bits == 9)
    {
        a->bits = 0;
        a->pulls = false;
        if (!a->count && !a->reading && a->shift & 1)
        {
            a->reading = true;
            a->moreWanted = true;
            a->count = 0;
            a->shift = adsByte(a);
            a->count = 1;
        }
        else if (a->reading)
        {
            if (!a->moreWanted)
            {
                a->active = false;
                return;
            }
            a->shift = adsByte(a);
            a->count++;
        }
        else
            a->count++;
        if (a->reading)
            a->pulls = !(a->shift & 0x80);
    }
    else if (fell && a->reading && a->bits)
        a->pulls = !(a->shift << a->bits & 0x80);
}
