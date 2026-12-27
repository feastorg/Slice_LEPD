// The photodiode currents: the whole sketch against a model of U9 on A2 and A3.
#include <vector> // before the macros of Arduino.h
#include <Arduino.h>
#include "ads1115_model.h"
#include "check.h"

// The timer registers, with the ATmega328P's bit numbers.
uint8_t TCCR0A, TCCR0B, TCCR1A, TCCR1B, TCCR2A, TCCR2B, OCR0A, OCR2A;
uint16_t OCR1A, OCR1B;
enum { WGM00 = 0, COM0A1 = 7, CS00 = 0, WGM10 = 0, COM1A1 = 7, COM1B1 = 5, CS10 = 0, WGM20 = 0, COM2A1 = 7, CS20 = 0 };

#include "../../src/main.cpp"

static Ads1115 u9;
static double realMs = 0;
static bool pullUps = true;           // the analog 5 V
static bool shortScl, shortSda;       // to ground
static int misuse = 0, steps = 0;     // A2 or A3 driven HIGH or pulled up; changes of the bus in this pass
static int cutAt = 0;                 // the supply fails and returns at this change

static void lines()
{
    const bool scl = pullUps && !shortScl && hostMode[A2] != OUTPUT;
    adsStep(&u9, scl, pullUps && !shortSda && hostMode[A3] != OUTPUT && !u9.pulls, realMs);
    // Its answer moves the data line, which is LOW or HIGH clock alike no START or STOP from it.
    u9.sda = pullUps && !shortSda && hostMode[A3] != OUTPUT && !u9.pulls;
    hostLevel[A2] = scl;
    hostLevel[A3] = u9.sda;
}
static void onPin(uint8_t pin)
{
    if (pin != A2 && pin != A3)
        return;
    // The output bit stays 0, whatever the line reads: only pinMode is allowed.
    misuse += hostMode[pin] != INPUT && hostMode[pin] != OUTPUT;
    steps++;
    if (cutAt && !--cutAt)
        adsPowerOn(&u9);
    lines();
}
static double hz = 0, share = 0; // the light flickers: fully as a sine, or in pulses with this share of the time
static void apply(double level);
static int longest = 0, together = 0; // changes in one pass; passes that used the bus and printed
static void run(int ms)
{
    static double core = 0;
    while (ms--)
    {
        // What U9 sees in this ms.
        for (int i = 0; i < (hz ? 8 : 1); i++)
        {
            const double at = realMs + i / 8.0, turn = fmod(at * hz / 1000, 1);
            if (hz)
                apply(share ? (turn < share) / share : 1 - cos(2 * M_PI * turn));
            adsSample(&u9, at);
        }
        realMs++;
        core += 8192.0 / 255;
        const unsigned long whole = (unsigned long)core;
        core -= whole;
        hostMs += whole;
        steps = 0;
        const size_t was = Serial.out.size();
        loop();
        longest = max(longest, steps);
        together += steps && Serial.out.size() != was;
    }
}
// The last LIGHT line of the next ms.
static std::string light_(int ms = 1100)
{
    Serial.out.clear();
    run(ms);
    const size_t at = Serial.out.rfind("LIGHT");
    return at == std::string::npos ? "" : Serial.out.substr(at, Serial.out.find('\r', at) - at);
}
static double supply = 5.0, parts = 1, swing = 0.03; // the analog 5 V; the bias divider's error; the amplifier ends that far below
static double mean[2]; // uA
static void apply(double level)
{
    const double uA[] = {mean[0] * level, mean[1] * level};
    for (int i = 0; i < 2; i++)
    {
        const double rest = supply * 0.009852 * parts, end = supply - swing;
        // At its end the amplifier lets its input fall by up to 0.45 V, the photodiode's forward voltage. The
        // rest of the light's current then stays in the photodiode.
        const double most = (end - rest + 0.45) / 15014.78e-6, through = uA[i] > most ? most : uA[i];
        const double out = uA[i] * 15014.78e-6 + rest;
        u9.bias[i] = rest + through * 14.78e-6;
        u9.volts[i] = (out > end ? end : out) - u9.bias[i];
    }
}
static void amps(double uA1, double uA2)
{
    mean[0] = uA1;
    mean[1] = uA2;
    apply(1);
}
// A conversion during a change gives something between.
static bool within(int ch, double a, double b)
{
    const double v = light.tenthsNa(ch) / 1e4;
    return light.state(ch) != LightAdc::Ok || (v > min(a, b) - 0.01 && v < max(a, b) + 0.01);
}
static double value(const std::string &l, int ch)
{
    const size_t at = l.find(ch ? " 2:" : " 1:");
    return at == std::string::npos ? NAN : atof(l.c_str() + at + 3);
}

int main()
{
    hostOnPin = onPin;
    hostLevel[2] = HIGH;
    u9.conversionMs = 139;
    adsPowerOn(&u9);
    lines();
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    amps(12.5, 0.0123);
    CHECK(light_(140) == "LIGHT uA 1:wait 2:wait"); // before the first value
    run(840); // the first line
    Serial.out.clear();
    run(5000);
    int st = 0, li = 0;
    for (size_t at = 0; (at = Serial.out.find("ST ", at)) != std::string::npos; at++)
        st++;
    for (size_t at = 0; (at = Serial.out.find("LIGHT", at)) != std::string::npos; at++)
        li++;
    CHECK(st == 5 && li == 5);
    CHECK(light_() == "LIGHT uA 1:12.5000 2:0.0125"); // steps of 0.52 nA

    // Every range, both ways round, and each photodiode on its own number.
    for (double a : {0.0, 0.0006, 0.1, 1.0, 13.0, 17.0, 17.2, 34.0, 35.0, 68.0, 70.0, 135.0, 138.0, 200.0, 219.98, 136.7, 3.0, 0.02})
        for (double b : {-0.0665, 5.0, 150.0})
        {
            amps(a, b);
            run(1200);
            const std::string l = light_();
            CHECK(fabs(value(l, 0) - a) <= 0.0006 + a * 0.0002 && fabs(value(l, 1) - b) <= 0.0006 + fabs(b) * 0.0002);
        }
    // A steady light never loses its value. A brighter one is there after three conversions and one of the
    // other photodiode, and one from 137 uA up after 2 s.
    for (double a : {0.02, 16.9, 68.2, 136.4, 136.7, 137.4, 137.6, 219.98, 273.0})
    {
        amps(0.01, 0.01);
        run(1500);
        amps(a, a);
        run(a < 136 ? 600 : 2000);
        for (int i = 0; i < 2000; i++)
        {
            run(1);
            CHECK(light.state(0) == LightAdc::Ok && light.state(1) == LightAdc::Ok);
            CHECK(labs(light.tenthsNa(0) - lround(a * 10000)) < 90);
        }
    }
    // Slowly up and down through all ranges, both photodiodes: after a step, no value is lost to a change of range.
    for (int k = -150; k <= 150; k++)
    {
        const double a = 134 * pow(1.06, -abs(k)), b = 134 * pow(1.06, abs(k) - 150);
        amps(a, b);
        run(1300);
        for (int i = 0; i < 700; i++)
        {
            run(1);
            CHECK(light.state(0) == LightAdc::Ok && light.state(1) == LightAdc::Ok);
        }
        CHECK(fabs(light.tenthsNa(0) / 1e4 - a) < 0.0006 + a * 0.0002 && fabs(light.tenthsNa(1) / 1e4 - b) < 0.0006 + b * 0.0002);
    }
    amps(-2.5, 0);
    run(700);
    CHECK(light_() == "LIGHT uA 1:-2.4994 2:0.0000" || fabs(value(light_(), 0) + 2.5) < 0.0006); // the wrong way round
    CHECK(light_()[11] == '-');

    // Too much light is said, never a number, from the first value on.
    for (double a : {273.2, 290.0, 330.0, 1000.0})
    {
        for (double from : {0.01, 100.0})
        {
            amps(from, 1);
            run(1500);
            amps(a, 1);
            run(700);
            const std::string l = light_();
            CHECK(l == "LIGHT uA 1:too bright 2:1.0000" || l == "LIGHT uA 1:too bright 2:0.9999");
        }
        amps(1, a);
        run(900);
        CHECK(light_().find("2:too bright") != std::string::npos);
    }
    // The limit follows the analog 5 V: the whole range with the 12 V on, and never a wrong number
    // below that, whatever the supply and the parts.
    for (double v = 2.4; v < 5.2; v += 0.1)
        for (double p : {0.961, 1.0, 1.039})
            for (double sw : {0.01, 0.03})
                for (double a = 130; a < 340; a += 3.7)
                {
                    supply = v;
                    parts = p;
                    swing = sw;
                    amps(a, 1);
                    run(1800);
                    const std::string l = light_();
                    if (l.find("1:too bright") == std::string::npos)
                        CHECK(fabs(value(l, 0) - a) < 0.05);
                    if (v > 4.84 && a < 273)
                        CHECK(fabs(value(l, 0) - a) < 0.05);
                    if (v > 3.69 && a < 205)
                        CHECK(fabs(value(l, 0) - a) < 0.05);
                }
    swing = 0.013;
    // The 12 V comes back at any moment: the end of the amplifier on USB is not shown as light.
    parts = 1;
    for (int phase = 0; phase < 900; phase += 9)
    {
        supply = 3.7;
        amps(260, 1);
        run(1500 + phase);
        supply = 5.0;
        amps(260, 1);
        for (int i = 0; i < 1500; i++)
        {
            run(1);
            CHECK(light.state(0) != LightAdc::Ok || labs(light.tenthsNa(0) - 2600000) < 100);
        }
        CHECK(light.state(0) == LightAdc::Ok);
    }
    // The same while the light has just risen: the bias from before it is no proof for the new value.
    u9.moment = true;
    for (int phase = 0; phase < 900; phase += 30)
        for (int gap = 0; gap < 900; gap += 15)
        {
            supply = 3.7;
            amps(200, 1);
            run(1500 + phase);
            amps(260, 1);
            run(gap);
            supply = 5.0;
            amps(260, 1);
            for (int i = 0; i < 1500; i++)
            {
                run(1);
                const int32_t v = light.tenthsNa(0);
                CHECK(light.state(0) != LightAdc::Ok || labs(v - 2000000) < 100 || labs(v - 2600000) < 100);
            }
        }
    // The 12 V fails for a while. From 0.42 s on one of the two biases always shows it. How much too low a
    // value can get in a shorter dip: 17 uA here, down to the amplifier's end on USB, 243 uA.
    u9.moment = false;
    for (int phase = 0; phase < 900; phase += 9)
        for (int dip : {50, 300, 420, 500, 800})
        {
            amps(260, 1);
            run(1500 + phase);
            supply = 3.7;
            amps(260, 1);
            for (int i = 0; i < 2500; i++)
            {
                if (i == dip)
                {
                    supply = 5.0;
                    amps(260, 1);
                }
                run(1);
                CHECK(dip < 420 ? within(0, 243, 260) : within(0, 260, 260));
            }
            CHECK(light.state(0) == LightAdc::Ok);
        }
    // One photodiode's bias says nothing about the other's value. And a good value is never called too bright.
    u9.moment = true;
    for (int phase = 0; phase < 900; phase += 3)
    {
        amps(250, 1);
        run(1500 + phase);
        supply = 3.7;
        amps(250, 260);
        run(310);
        supply = 5.0;
        amps(250, 260);
        for (int i = 0; i < 1500; i++)
        {
            run(1);
            CHECK(light.state(1) != LightAdc::Ok || light.tenthsNa(1) < 10100 || labs(light.tenthsNa(1) - 2600000) < 100);
        }
        amps(1, 1);
        run(1500);
        amps(200, 1);
        for (int i = 0; i < 1500; i++)
        {
            run(1);
            CHECK(light.state(0) != LightAdc::Bright);
        }
    }
    u9.moment = false;
    // Both bright, and a bias of 0, as with its input shorted: the other photodiode still gets its turn.
    amps(250, 260);
    run(3000);
    CHECK(fabs(value(light_(), 0) - 250) < 0.01 && fabs(value(light_(), 1) - 260) < 0.01);
    u9.bias[0] = 0;
    run(3000);
    CHECK(light_().find("1:too bright 2:260.0") != std::string::npos);
    amps(1, 0.01);
    run(1500);
    // On the way there, no line shows the end of a range.
    for (int phase = 0; phase < 320; phase += 7)
    {
        amps(16, 16);
        run(1500 + phase);
        amps(100, 1000);
        Serial.out.clear();
        for (int i = 0; i < 700; i++)
        {
            run(1);
            CHECK(within(0, 16, 100) && within(1, 16, 34.2));
            CHECK(light.state(0) != LightAdc::Bright);
        }
    }
    // Light that flickers fully, at both mains frequencies, in every range and just beside every limit: right
    // within 3 % up to half of U9's widest range, as a conversion holds no whole number of its periods. The range
    // settles: no value is lost to a change of range.
    for (double f : {100.0, 120.0})
        for (int ms : {125, 139})
            for (double a : {0.5, 3.4, 6.8, 8.4, 8.6, 12.0, 13.7, 16.9, 17.2, 25.0, 27.3, 34.0, 34.3, 50.0, 54.6, 67.0, 69.0, 100.0, 129.0})
            {
                u9.conversionMs = ms;
                hz = f;
                amps(a, a / 3);
                run(2500);
                for (int i = 0; i < 4000; i++)
                {
                    run(1);
                    CHECK(light.state(0) == LightAdc::Ok && light.state(1) == LightAdc::Ok);
                    CHECK(fabs(light.tenthsNa(0) / 1e4 / a - 1) < 0.03 && fabs(light.tenthsNa(1) / 1e4 / (a / 3) - 1) < 0.03);
                }
            }
    // What the README says does slip through, too low: a sine above that half, and short pulses at any brightness.
    struct { double share, mean, reads; } low[] = {{0, 200, 171}, {0.2, 25, 3.4}};
    for (const auto &l : low)
    {
        amps(0.1, 1);
        run(1500);
        share = l.share;
        amps(l.mean, 1);
        run(3000);
        CHECK(fabs(value(light_(), 0) / l.reads - 1) < 0.05);
    }
    hz = share = 0;
    u9.conversionMs = 139;
    amps(3, 4);
    run(1500);
    CHECK(fabs(value(light_(), 0) - 3) < 0.001 && fabs(value(light_(), 1) - 4) < 0.001);

    // A stop while U9 works, at any moment of its cycle: dark in the same pass.
    amps(3, 4);
    run(1500);
    for (int phase = 0; phase < 320; phase++)
    {
        Serial.in = "SET 1 100\n";
        run(60);
        CHECK(OCR0A == 100 && light.state(0) == LightAdc::Ok);
        run(phase % 5);
        hostLevel[2] = LOW;
        run(1);
        CHECK(OCR0A == 0);
        hostLevel[2] = HIGH;
        run(60);
    }

    // A value that waited for its bias when U9 went away does not come back.
    for (int phase = 0; phase < 600; phase += 6)
    {
        amps(250, 4);
        run(2000 + phase);
        u9.absent = true;
        lines();
        run(700);
        amps(3, 4);
        u9.absent = false;
        lines();
        for (int i = 0; i < 1500; i++)
        {
            run(1);
            CHECK(within(0, 3, 3));
        }
    }

    // No converter: no answer, no analog 5 V, a line shorted. It says so, and comes back by itself.
    for (int fault = 0; fault < 5; fault++)
    {
        bool *const f[] = {&u9.absent, &shortScl, &shortSda};
        if (fault < 3)
            *f[fault] = true;
        else if (fault == 3)
            pullUps = u9.on = false;
        else
            shortScl = shortSda = true;
        lines();
        run(700);
        CHECK(light_() == "LIGHT no converter");
        CHECK(light_().find(':') == std::string::npos);
        // The LEDs and the stop go on meanwhile
        Serial.in = "SET 1 100\n";
        run(8);
        CHECK(OCR0A == 100);
        hostLevel[2] = LOW;
        run(1);
        CHECK(OCR0A == 0);
        hostLevel[2] = HIGH;
        run(60);
        if (fault < 3)
            *f[fault] = false;
        shortScl = shortSda = false;
        pullUps = true;
        if (fault == 3)
            adsPowerOn(&u9);
        lines();
        run(1000);
        const std::string l = light_();
        CHECK(fabs(value(l, 0) - 3) < 0.001 && fabs(value(l, 1) - 4) < 0.001);
    }

    // The supply fails and returns, at any moment and at any change of the lines: no wrong value.
    amps(3, 4);
    for (int at = 1; at < 420; at++)
    {
        cutAt = at;
        for (int i = 0; i < 1100; i++)
        {
            run(1);
            CHECK(light.state(0) != LightAdc::Ok || labs(light.tenthsNa(0) - 30000) < 12);
            CHECK(light.state(1) != LightAdc::Ok || labs(light.tenthsNa(1) - 40000) < 12);
        }
        CHECK(!cutAt);
        run(800);
        CHECK(light.state(0) == LightAdc::Ok && light.state(1) == LightAdc::Ok);
    }
    for (int ms = 0; ms < 320; ms += 3)
    {
        run(ms);
        adsPowerOn(&u9);
        lines();
        for (int i = 0; i < 700; i++)
        {
            run(1);
            CHECK(light.state(0) != LightAdc::Ok || labs(light.tenthsNa(0) - 30000) < 12);
            CHECK(light.state(1) != LightAdc::Ok || labs(light.tenthsNa(1) - 40000) < 12);
        }
        run(800);
        CHECK(light.state(0) == LightAdc::Ok && light.state(1) == LightAdc::Ok);
    }

    // The Nano is reset in the middle of a transfer, at each of its changes: U9 may hold the data line.
    int held = 0;
    for (int at = 0; at < 400; at++)
    {
        amps(0, 0); // a value of 0 holds the line longest
        run(700);
        // A read of the value, cut after `at` changes, then a new start.
        amps(3, 4);
        static int left;
        left = at / 2;
        struct Cut {};
        hostOnPin = [](uint8_t pin) { onPin(pin); if ((pin == A2 || pin == A3) && !left--) throw Cut{}; };
        SoftBus bus;
        uint16_t v;
        try { bus.read(0x90, at % 2, &v); } catch (Cut) {}
        hostOnPin = onPin;
        pinMode(A2, INPUT);
        pinMode(A3, INPUT);
        held += u9.pulls;
        light = LightAdc();
        run(900);
        CHECK(light.state(0) == LightAdc::Ok && labs(light.tenthsNa(0) - 30000) < 12);
        CHECK(light.state(1) == LightAdc::Ok && labs(light.tenthsNa(1) - 40000) < 12);
    }
    CHECK(held > 5);

    // The clock may run for 50 days.
    hostMs = 0xFFFFFFFFUL - 20000;
    run(3000);
    CHECK(fabs(value(light_(), 0) - 3) < 0.001);

    CHECK(!misuse && !hostHigh[A2] && !hostHigh[A3]);
    CHECK(!u9.badSettings && u9.conversions > 1000);
    CHECK(longest < 150);  // changes in one pass
    CHECK(!together);      // and that pass does nothing else
    // The longest line fits the empty transmit buffer.
    amps(-219.4567, -219.4567);
    CHECK(light_(2000).size() <= 38);
    printf("test_light: at most %d changes of the lines in a pass\n", longest);
    return checkReport("test_light");
}
