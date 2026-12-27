// The two-wire bus to U9, in software: A2 is the clock, A3 the data. Both lines have a pull-up to the
// analog 5 V, which can be missing while the Nano runs. So a pin only ever pulls LOW or lets go: it is
// never driven HIGH and gets no pull-up. pinMode() alone does that, as the pins' output bits stay 0.
// read() is the longest, up to 1.7 ms (1.4 simulated, without the clock's interrupt). On a stuck line it ends at once.
#pragma once
#include <Arduino.h>

class SoftBus
{
public:
    // After a reset in the middle of a transfer the other side may still hold the data line. Up to nine
    // clocks bring it to a HIGH bit, where the next START ends its transfer.
    void letGo()
    {
        release(SDA_PIN);
        for (uint8_t i = 0; i < 9 && release(SCL_PIN) && !digitalRead(SDA_PIN); i++)
            pull(SCL_PIN);
        release(SCL_PIN);
    }
    // Writes n bytes, the first of them the address. False if a byte is not answered.
    bool write(const uint8_t *b, uint8_t n)
    {
        bool ok = start();
        while (ok && n--)
            ok = put(*b++);
        return stop() && ok;
    }
    // Reads the 16 bits of a register.
    bool read(uint8_t address, uint8_t reg, uint16_t *v)
    {
        const uint8_t select[] = {address, reg};
        uint8_t hi = 0, lo = 0;
        const bool ok = write(select, 2) && start() && put(address | 1) && get(&hi, true) && get(&lo, false);
        *v = (uint16_t)hi << 8 | lo;
        return stop() && ok;
    }

private:
    static const uint8_t SCL_PIN = A2, SDA_PIN = A3;

    static void pull(uint8_t pin) { pinMode(pin, OUTPUT); }
    // Lets go, and says whether the pull-up lifts the line, which takes it under 1 us.
    static bool release(uint8_t pin)
    {
        pinMode(pin, INPUT);
        for (uint8_t i = 0; i < 5; i++)
            if (digitalRead(pin))
                return true;
        return false;
    }
    bool start()
    {
        if (!release(SDA_PIN) || !release(SCL_PIN))
            return false;
        pull(SDA_PIN);
        pull(SCL_PIN);
        return true;
    }
    bool stop()
    {
        pull(SCL_PIN);
        pull(SDA_PIN);
        const bool ok = release(SCL_PIN);
        release(SDA_PIN);
        return ok;
    }
    static bool clock(bool *level)
    {
        const bool ok = release(SCL_PIN);
        *level = digitalRead(SDA_PIN);
        pull(SCL_PIN);
        return ok;
    }
    static void set(bool level)
    {
        if (level)
            release(SDA_PIN);
        else
            pull(SDA_PIN);
    }
    bool put(uint8_t b)
    {
        bool level;
        for (uint8_t i = 0; i < 8; i++, b <<= 1)
        {
            set(b & 0x80);
            if (!clock(&level))
                return false;
        }
        release(SDA_PIN);
        return clock(&level) && !level; // LOW is the answer
    }
    bool get(uint8_t *b, bool more)
    {
        bool level;
        release(SDA_PIN);
        for (uint8_t i = 0; i < 8; i++)
        {
            if (!clock(&level))
                return false;
            *b = *b << 1 | level;
        }
        set(!more);
        return clock(&level);
    }
};
