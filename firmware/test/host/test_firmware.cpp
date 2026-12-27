// The firmware: PWM setup, the serial commands, the cap and the e-stop.
#include <vector> // before the macros of Arduino.h
#include <Arduino.h>
#include "check.h"
#include "late_byte.h"

// No converter here: test_light.cpp has one. Its bus still takes a pass now and then.

// The timer registers, with the ATmega328P's bit numbers.
uint8_t TCCR0A, TCCR0B, TCCR1A, TCCR1B, TCCR2A, TCCR2B, OCR0A = 77, OCR2A = 77;
uint16_t OCR1A = 77, OCR1B = 77;
enum { WGM00 = 0, COM0A1 = 7, CS00 = 0, WGM10 = 0, COM1A1 = 7, COM1B1 = 5, CS10 = 0, WGM20 = 0, COM2A1 = 7, CS20 = 0 };

#include "../../src/main.cpp"

static bool leds(int a, int b, int c, int d) { return OCR0A == a && OCR1A == b && OCR1B == c && OCR2A == d; }
// Real milliseconds: the core's clock runs 8192 / 255 times faster.
static void run(int ms)
{
    static double core = 0;
    while (ms--)
    {
        core += 8192.0 / 255;
        const unsigned long whole = (unsigned long)core;
        core -= whole;
        hostMs += whole;
        loop();
    }
}
static std::string send(const char *s)
{
    Serial.out.clear();
    Serial.in += s;
    Serial.in += "\n";
    run(4); // three passes may print the state, the light, or ask for the converter
    const size_t at = Serial.out.find("OK"), err = Serial.out.find("ERR");
    return at != std::string::npos ? Serial.out.substr(at) : err != std::string::npos ? Serial.out.substr(err) : "";
}

int main()
{
    // Held at power-up.
    hostLevel[2] = LOW;
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    CHECK(hostMode[2] == INPUT);
    for (int p : {6, 9, 10, 11})
        CHECK(hostMode[p] == OUTPUT && hostLevel[p] == LOW);
    CHECK(leds(0, 0, 0, 0));
    CHECK(TCCR0A == 0x81 && TCCR0B == 0x01); // phase correct, clk/1, non-inverting
    CHECK(TCCR1A == 0xA1 && TCCR1B == 0x01);
    CHECK(TCCR2A == 0x81 && TCCR2B == 0x01);
    CHECK(hostWdtWentOff && hostWdtOn);
    CHECK(send("SET 1 100") == "ERR: ESTOP\r\n");
    CHECK(send("SET 1 0") == "OK: duty 0\r\n");
    CHECK(leds(0, 0, 0, 0));
    CHECK(bsc_host_led_frame[1] == 50 && bsc_host_led_frame[0] == 0);

    hostLevel[2] = HIGH;
    run(20);
    CHECK(send("SET 1 100") == "ERR: ESTOP\r\n"); // inside the 25 ms release debounce
    run(20);
    CHECK(bsc_host_led_frame[1] == 0 && bsc_host_led_frame[0] == 25);

    // Each channel on its own output.
    CHECK(send("SET 1 100") == "OK: duty 100, wait until pd is steady\r\n");
    CHECK(leds(100, 0, 0, 0));
    send("SET 2 110");
    send("SET 3 120");
    send("SET 4 130");
    CHECK(leds(100, 110, 120, 130));

    // Low duty is off, and the cap holds at the 50 °C assumed at boot.
    CHECK(send("SET 1 10") == "OK: duty 0\r\n");
    CHECK(leds(0, 110, 120, 130));
    CHECK(send("SET 1 201")[0] == 'E');
    CHECK(send("SET 1 200") == "OK: duty 200, wait until pd is steady\r\n");
    CHECK(send("AMBIENT 25") == "OK: cap 255\r\n");
    CHECK(send("SET 1 255") == "OK: duty 255, wait until pd is steady\r\n");

    // Warmer: channels above the new cap come down to it.
    send("AMBIENT 70");
    CHECK(leds(cap, 102, 102, 102) && cap == 102);
    CHECK(send("AMBIENT 85") == "OK: cap 0\r\n");
    CHECK(leds(0, 0, 0, 0));
    send("AMBIENT 25");
    CHECK(leds(0, 0, 0, 0)); // and nothing comes back by itself

    // Anything else is refused and changes nothing.
    send("SET 2 50");
    for (const char *bad : {"SET 5 10", "SET 0 10", "SET 1 256", "SET 1 -1", "SET 1 1x", "SET 1", "SET 1 2 3", "AMBIENT nan",
                            "AMBIENT 200", "AMBIENT", "OFF now", "set 1 10", "SET 1 00000000000000000000000010"})
        CHECK(send(bad)[0] == 'E');
    CHECK(leds(0, 50, 0, 0) && cap == 255);

    // One LOW sample turns every LED off, and release does not turn them on.
    send("SET 4 60");
    hostLevel[2] = LOW;
    run(1);
    CHECK(leds(0, 0, 0, 0));
    hostLevel[2] = HIGH;
    run(100);
    CHECK(leds(0, 0, 0, 0));
    send("SET 3 60");
    CHECK(leds(0, 0, 60, 0));
    send("OFF");
    CHECK(leds(0, 0, 0, 0));

    // The state, once per real second.
    hostAnalog[A0] = 312;
    hostAnalog[A1] = 10;
    Serial.out.clear();
    run(5000);
    int lines = 0;
    for (size_t at = 0; (at = Serial.out.find("ST ", at)) != std::string::npos; at++)
        lines++;
    CHECK(lines == 5);
    CHECK(Serial.out.find("\r\nLIGHT no converter\r\n") != std::string::npos);
    CHECK(Serial.out.find("ST estop:0 cap:255 led:0,0,0,0 pd:312,10\r\n") != std::string::npos);
    for (int i = 0; i < 4; i++)
        duty[i] = 255;
    hostAnalog[A0] = hostAnalog[A1] = 1023;
    Serial.out.clear();
    printState();
    CHECK(Serial.out.size() <= 63);

    // The e-stop is read while the transmit buffer is busy too.
    send("SET 1 60");
    Serial.room = 0;
    hostLevel[2] = LOW;
    run(1);
    CHECK(leds(0, 0, 0, 0));

    // 62 bytes waiting are safe. 63 fill the buffer, so bytes may be lost: the
    // LEDs go off and nothing in hand or waiting is used.
    Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
    hostLevel[2] = HIGH;
    run(30);
    send("AMBIENT 25");
    CHECK(cap == 255);
    CHECK(send("SET 1 100") == "OK: duty 100, wait until pd is steady\r\n");
    Serial.in = std::string(61, ' ') + "\n";
    run(4);
    CHECK(leds(100, 0, 0, 0));
    Serial.in = "SET 2 1"; // half a line in hand
    run(4);
    Serial.out.clear();
    Serial.in = "SET 1 150\nAMBIENT 5\n" + std::string(43, '\n');
    Serial.room = 0; // and it is seen while commands wait for a line to go out
    run(1);
    Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
    CHECK(leds(0, 0, 0, 0));
    CHECK(Serial.out.find("ERR: OVERRUN") != std::string::npos);
    CHECK(Serial.in.empty());
    // Nothing is taken until the line has been idle for 100 ms.
    Serial.out.clear();
    for (int i = 0; i < 5; i++)
    {
        Serial.in = "SET 1 150\nAMBIENT 5\n";
        run(95);
    }
    CHECK(leds(0, 0, 0, 0) && cap == 200);
    CHECK(Serial.out.find("OK") == std::string::npos);
    run(10);
    CHECK(send("50")[0] == 'E'); // the rest of the half line
    CHECK(leds(0, 0, 0, 0));
    CHECK(send("SET 1 100") == "OK: duty 100, wait until pd is steady\r\n");

    // A warmer ambient than the default keeps its lower cap.
    send("AMBIENT 70");
    Serial.in = std::string(63, '\n');
    run(1);
    CHECK(cap == 102);

    // A line that was begun before a stop, or during one, does not run after it,
    // whether it has been read or still waits in the receive buffer. One begun
    // after the release does.
    run(200);
    struct { const char *before, *during, *after; } split[] = {
        {"SET 1 1", "", "00\n"}, {"", "SET 1 1", "00\n"}, {"SET 1 100", "", "\n"}, {"", "SET 1", " 100\n"}};
    for (int unread = 0; unread < 2; unread++)
        for (const auto &l : split)
        {
            Serial.out.clear();
            Serial.room = unread ? 0 : SERIAL_TX_BUFFER_SIZE - 1;
            Serial.in = l.before;
            run(4);
            hostLevel[2] = LOW;
            run(50);
            Serial.in += l.during;
            run(4);
            hostLevel[2] = HIGH;
            run(50);
            Serial.in += l.after;
            Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
            run(5);
            CHECK(leds(0, 0, 0, 0));
            CHECK(Serial.out.find("ERR: STALE, send it again\r\n") != std::string::npos);
            CHECK(send("SET 1 100") == "OK: duty 100, wait until pd is steady\r\n");
        }
    // An OFF counts whatever is before it in its line, a cut one or too much, and a zero
    // byte does not hide it. With more text behind it, it does nothing.
    struct { std::string off; bool off_; } ends[] = {
        {"OFF", true}, {" off \r", true}, {std::string("OFF\0", 4), true}, {"OFF 1", false}, {"OFFF", false}, {"O FF", false}, {"OF", false}, {"OFFS", false}};
    for (const std::string &cut : {std::string(), std::string("SET 1 1"), std::string("AMBIENT 2"), std::string("O"), std::string("OF"), std::string("OFF "),
                                   std::string("SET\0", 4), std::string(23, 'x'), std::string(60, '7')})
        for (const auto &e : ends)
        {
            if (cut == "O" && e.off == "OF")
                continue;
            send("OFF");
            send("SET 1 100");
            send("SET 4 100");
            Serial.in = cut;
            run(4);
            Serial.out.clear();
            Serial.in += e.off + "\n";
            run(4);
            CHECK((Serial.out.find("OK: off\r\n") != std::string::npos) == e.off_ && (Serial.out.find("ERR: ") == std::string::npos) == e.off_);
            CHECK(e.off_ ? leds(0, 0, 0, 0) : leds(100, 0, 0, 100));
            CHECK(send("SET 1 90")[0] == 'O' && OCR0A == 90); // the next line is a new one
        }
    send("OFF");
    // Half a line that stops for 5 s is dropped: neither its rest nor a line end runs it.
    // An OFF in it counts, also with its rest only.
    struct { const char *half, *rest, *reply; int l1, l4; } cuts[] = {
        {"SET 1 90", "\n", "ERR: line cut", 100, 100}, {"SET 1 9", "0\n", "ERR: line cut", 100, 100}, {"SET 1", "SET 4 90\n", "ERR: line cut", 100, 90},
        {"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", "SET 4 90\n", "ERR: line cut", 100, 90}, {"OFF", "\n", "OK: off", 0, 0},
        {"SET 1 1OFF ", "SET 1 90\n", "OK: off", 90, 0}, {"OF", "F\n", "ERR: line cut", 0, 0}};
    for (const auto &c : cuts)
    {
        send("SET 1 100");
        send("SET 4 100");
        Serial.in = c.half;
        run(4);
        Serial.out.clear();
        run(4900);
        CHECK(leds(100, 0, 0, 100) && Serial.out.find("ERR") == std::string::npos);
        run(200);
        CHECK(Serial.out.find(c.reply) != std::string::npos); // with nothing behind it
        if (strstr(c.half, "OFF"))
            CHECK(leds(0, 0, 0, 0));
        Serial.in = c.rest;
        run(5);
        CHECK(Serial.out.find(c.reply) != std::string::npos && leds(c.l1, 0, 0, c.l4));
        CHECK((Serial.out.find("ERR") != std::string::npos) == (c.reply[0] == 'E'));
    }
    send("OFF");
    // What is left of an old line does not make the next one old.
    Serial.in = "SET 1 1";
    run(4);
    hostLevel[2] = LOW;
    run(5);
    hostLevel[2] = HIGH;
    run(5000);
    Serial.in = "SET 1 80\n";
    run(4);
    CHECK(leds(80, 0, 0, 0));
    run(6000);
    CHECK(send("SET 1 85").substr(0, 11) == "OK: duty 85"); // nor does a pause between two lines
    CHECK(Serial.out.find("ERR") == std::string::npos);
    // One typed slowly counts, in real seconds.
    for (const char *k : {"SET 1", " ", "9", "0", "\n"})
    {
        run(4900);
        Serial.in = k;
        run(4);
    }
    CHECK(leds(90, 0, 0, 0));
    // A byte that is there when the 5 s end, but waits behind a reply, is not late.
    Serial.in = "SET 1 9";
    run(4);
    Serial.room = 0;
    run(4990);
    Serial.in = "5\n";
    run(100);
    Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
    run(4);
    CHECK(leds(95, 0, 0, 0));
    lateByte::test(run, [] { return OCR0A == 90; }, "SET 1 9", "0\n", "SET 1 90\n", "SET 1 1OFF");
    lateByte::cuts(run, [] { return std::vector<int>{OCR0A, OCR1A, OCR1B, OCR2A, cap}; }, {"SET 1 100", "SET 4 90", " SET  3  50 ", "AMBIENT 5"});
    send("OFF");

    // Of these lines an OFF still counts. No other one does anything, a SET to 0
    // included.
    struct { const char *before, *after, *reply; bool all, first; } offs[] = {
        {"OF", "F\n", "OK: off", true, true}, {"OFF", "\n", "OK: off", true, true}, {"", "OFF\n", "OK: off", true, true},
        {"SET 1 ", "0\n", "ERR: STALE", false, false}, {"SET 1 0", "\n", "ERR: STALE", false, false}, {"SET 1", " 5\n", "ERR: STALE", false, false},
        {"SET 1 0", "0 7\n", "ERR: too many", false, false}, {"SET 1 0", " 7\n", "ERR: too many", false, false},
        {"OFF ", "SET 1 0\n", "ERR: too many", false, false}, {"OFF", " 1\n", "ERR: STALE", false, false},
        {"SET 5 ", "0\n", "ERR: STALE", false, false}, {"SET 1 1", "0\n", "ERR: STALE", false, false},
        {"AMB", "IENT 5\n", "ERR: STALE", false, false},
        {"OFF                                             ", "\n", "OK: off", true, true}, {"SET 1 5 ", "OFF\n", "OK: off", true, true}};
    for (int unread = 0; unread < 2; unread++)
        for (const auto &l : offs)
        {
            send("OFF");
            const uint8_t was = cap;
            Serial.in = "";
            Serial.room = unread ? 0 : SERIAL_TX_BUFFER_SIZE - 1;
            Serial.in = l.before;
            run(4);
            hostLevel[2] = LOW;
            run(50);
            hostLevel[2] = HIGH;
            run(20);
            if (!*l.before)
                Serial.in = "O"; // unread when the release is seen
            run(30);
            drive(0, 100); // as if something newer lit them, to see what the line does
            drive(1, 100);
            Serial.out.clear();
            Serial.in += *l.before ? l.after : "FF\n";
            Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
            run(4);
            CHECK(leds(l.first ? 0 : 100, l.all ? 0 : 100, 0, 0) && cap == was);
            CHECK(Serial.out.find(l.reply) != std::string::npos);
            CHECK(send("SET 3 90")[0] == 'O'); // the next line is a new one
        }

    // A stop that ends while bytes are still being dropped does not make the
    // first line after them an old one.
    Serial.in = std::string(63, 'x');
    hostLevel[2] = LOW;
    run(50);
    hostLevel[2] = HIGH;
    for (int i = 0; i < 60; i++)
    {
        Serial.in += "SET 1 100\n";
        run(1);
    }
    run(150);
    CHECK(leds(0, 0, 0, 0));
    CHECK(send("SET 1 100") == "OK: duty 100, wait until pd is steady\r\n");

    CHECK(send("SET 1 50 7")[0] == 'E');
    Serial.out.clear();
    Serial.in = std::string("SET 1 50\0\n", 10); // a zero byte does not end a line
    run(4);
    CHECK(leds(100, 0, 0, 0));
    return checkReport("test_firmware");
}
