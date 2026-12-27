// The two photodiode currents, from U9 (ADS1115): AIN0 - AIN1 is photodiode 1, AIN2 - AIN3 photodiode 2,
// 15 mV per uA. Single conversions of 125 ms, in turn, each in the range that suits the last one.
//
// U9 forgets its settings when the 12 V fails. So they are written for every conversion, and read back
// after it: a value counts only if they are still there. Nothing here waits: poll() does one
// step, 1.7 ms at most, and says so.
#pragma once
#include "soft_bus.h"

class LightAdc
{
public:
    enum State : uint8_t
    {
        Wait,   // no value yet
        Ok,     // tenthsNa() is the current
        Bright, // too much light: no value
        None,   // U9 does not answer
    };
    State state(uint8_t ch) const { return state_[ch]; }
    // The current in 0.1 nA, only while state() is Ok. Below 0 is dark within U6's offset, or a photodiode
    // the wrong way round.
    int32_t tenthsNa(uint8_t ch) const { return value_[ch]; }

    // Call every pass with a clock in ms. True if it used the bus.
    bool poll(uint32_t now)
    {
        uint16_t v;
        switch (step_)
        {
        case Start:
            if (now - since_ < pause_)
                return false;
            pause_ = 0;
            since_ = now;
            next(start(), Fetch);
            return true;
        case Fetch:
            if (now - since_ < CONVERSION_MS)
                return false;
            next(bus_.read(ADDRESS, CONVERSION, &v), Verify);
            raw_ = (int16_t)v;
            return true;
        default:
            // After the value, so that a supply that failed before it was read shows too.
            next(bus_.read(ADDRESS, CONFIG, &v) && v == settings(), Start);
            if (step_ == Start && !pause_)
                take();
            return true;
        }
    }

private:
    enum Step : uint8_t { Start, Fetch, Verify };
    static const uint8_t ADDRESS = 0x48 << 1, CONVERSION = 0, CONFIG = 1;
    static const uint8_t WIDEST = 1, NARROWEST = 5; // PGA codes: +/-4.096 V, halved at each, to +/-0.256 V
    static const uint32_t CONVERSION_MS = 145;      // 125 ms, 139 with its clock at the slow end
    static const uint32_t RETRY_MS = 500;
    // From here, half of the widest range, a value counts only if the analog 5 V is high enough
    // for it: 2.06 V or 137 uA.
    static const int16_t CHECKED = 16500;

    // The amplifier ends a little under its supply: 5 V, or about 3.7 V on USB alone. Its bias, on AIN1 or
    // AIN3, is 0.985 % of that supply, plus 14.8 ohm times the photodiode's current. This is the least bias
    // for a value, both in steps of U9. No false value gets through with parts up to 6 % off, and they are 4 %
    // at worst: R41/R43 2 %, R33/R34 0.7, U5 0.3, U9 0.8. That includes the 0.5 mV that the photodiode adds
    // at the amplifier's end, where its forward voltage drives a little more current through R45.
    static int16_t leastBias(int16_t value) { return 270 + value * 23L / 128; }

    // Single conversion at 8 per second, comparator off. The top bit starts it, and reads 1 when it is done.
    uint16_t settings() const
    {
        const uint8_t input = bias_ ? (ch_ ? 7 : 5) : (ch_ ? 3 : 0);
        return 0x8103 | input << 12 | (bias_ ? NARROWEST : range_[ch_]) << 9;
    }

    bool start()
    {
        const uint16_t s = settings();
        const uint8_t b[] = {ADDRESS, CONFIG, (uint8_t)(s >> 8), (uint8_t)s};
        bus_.letGo();
        return bus_.write(b, sizeof b);
    }
    void next(bool ok, Step step)
    {
        step_ = ok ? step : Start;
        if (ok)
            return;
        state_[0] = state_[1] = None;
        before_ = held_ = 0;
        bias_ = false;
        pause_ = RETRY_MS;
    }
    void take()
    {
        uint8_t &range = range_[ch_];
        State &state = state_[ch_];
        if (bias_)
        {
            bias_ = false;
            if (!held_) // the one before the value, which comes next
            {
                before_ = raw_ > 0 ? raw_ : 1; // 0 is none
                return;
            }
            // Both directly before and directly after the value, the supply must have been enough for it:
            // the 12 V may come back in between.
            const int16_t least = leastBias(held_);
            state = before_ < least || raw_ < least ? Bright : Ok;
            value_[ch_] = held_ * 250L / 3;
            turn();
            return;
        }
        int32_t size = raw_ < 0 ? -(int32_t)raw_ : raw_;
        if (size >= 16384 && range != WIDEST)
        {
            // Over half: the same photodiode again, in the widest range. U9 averages over the conversion, so the
            // clipped peaks of flickering light show only as a value that is too low. Half leaves room for
            // peaks of twice the mean.
            range = WIDEST;
            state = Wait;
            return;
        }
        if (size >= 32767)
            state = Bright;
        else if (raw_ >= CHECKED) // only in the widest range
        {
            bias_ = true;
            if (before_)
                held_ = raw_;
            // Otherwise it was only a look: its bias comes next, then the value once more.
            return;
        }
        else
        {
            state = Ok;
            value_[ch_] = raw_ * 250L / (3L << (range - WIDEST)); // 8.33 nA a step in the widest range
            for (; range < NARROWEST && size < 6554; size *= 2) // 20 %, so 40 % in the next one
                range++;
        }
        turn();
    }
    void turn()
    {
        ch_ = !ch_;
        before_ = held_ = 0;
    }

    SoftBus bus_;
    State state_[2] = {Wait, Wait};
    int32_t value_[2] = {0, 0};
    uint8_t range_[2] = {WIDEST, WIDEST};
    uint8_t ch_ = 0;
    Step step_ = Start;
    int16_t raw_ = 0;               // the last conversion
    int16_t before_ = 0, held_ = 0; // the bias before a bright value; that value, while the bias after it runs
    bool bias_ = false;             // this conversion is the bias
    uint32_t since_ = 0, pause_ = 0;
};
