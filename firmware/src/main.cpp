// Slice_LEPD: four LED current sinks and two photodiode inputs.
//
// Serial, 115200 baud, one command per line:
//   SET <1-4> <0-255>  LED channel duty; refused above the cap
//   AMBIENT <C>        air temperature at the LEDs, -40 to 125; sets the cap
//   OFF                all LEDs off
// Every second it prints the state, with the duties as driven and the
// photodiode inputs A0 and A1 in the Nano's ADC counts, and the photodiode
// currents from U9 in uA:
//   ST estop:0 cap:200 led:128,0,0,0 pd:312,10
//   LIGHT uA 1:98.4417 2:0.0031
#include <Arduino.h>
#include <avr/wdt.h>
#include <bread_slice_core.h>
#include <bsc_status_led.h>

#include "led_clock.h"
#include "led_duty.h"
#include "light_adc.h"

static const uint8_t CHANNELS = 4;
static const uint8_t PWM_PIN[CHANNELS] = {6, 9, 10, 11}; // OC0A, OC1A, OC1B, OC2A
static const uint8_t ESTOP_PIN = 2;
static const unsigned long PRINT_MS = 1000;
static const unsigned long RX_IDLE_MS = 100;
static const unsigned long RX_LINE_MS = 5000; // a line that stops for longer is dropped

// The board has no temperature sensor. Until AMBIENT says otherwise, assume
// a warm place.
static const float DEFAULT_AMBIENT_C = 50.0f;

// Bus e-stop, LOW = stop. No internal pull-up: it would hold an open line at
// run.
static bsc::EStop estop(ESTOP_PIN, bsc::EStop::NoPullUp);
static bsc::StatusLed statusLed;
static LedClock ledClock;
static LightAdc light;

static uint8_t duty[CHANNELS]; // as driven
static uint8_t cap;

static void drive(uint8_t ch, uint8_t d)
{
    duty[ch] = d;
    switch (ch)
    {
    case 0: OCR0A = d; break;
    case 1: OCR1A = d; break;
    case 2: OCR1B = d; break;
    case 3: OCR2A = d; break;
    }
}

static void allOff()
{
    for (uint8_t ch = 0; ch < CHANNELS; ch++)
        drive(ch, 0);
}

static void setAmbient(float c)
{
    cap = dutyCap(c);
    for (uint8_t ch = 0; ch < CHANNELS; ch++)
        if (duty[ch] > cap)
            drive(ch, dutyFloor(cap));
}

// 8-bit phase correct PWM at clk/1 on all three timers: 16 MHz / 510 =
// 31.4 kHz, which the DAC filters are sized for. A duty of 0 is a steady LOW
// and 255 a steady HIGH in this mode. From here on millis() and delay() run
// 32 times too fast: use ledClock.
static void pwmBegin()
{
    allOff();
    noInterrupts();
    TCCR0A = _BV(COM0A1) | _BV(WGM00);
    TCCR0B = _BV(CS00);
    TCCR1A = _BV(COM1A1) | _BV(COM1B1) | _BV(WGM10);
    TCCR1B = _BV(CS10);
    TCCR2A = _BV(COM2A1) | _BV(WGM20);
    TCCR2B = _BV(CS20);
    interrupts();
    ledClock.begin(millis());
}

static void onEstop(bsc::EStop::Event e)
{
    // Nothing comes back on release until a new SET.
    if (e == bsc::EStop::Pressed)
        allOff();
}

static uint8_t offSeen = 0; // letters of an OFF at the end of what was read

// Follows every byte of the lines. At the end of one that ends in OFF it turns the LEDs
// off, whatever is before it, and returns true: refused behind a cut line, it would
// leave them on.
static bool takeOff(char c)
{
    if (c == '\r' || c == '\0' || (c == ' ' && offSeen == 3))
        return false;
    c = toupper(c);
    if (c == '\n' && offSeen == 3)
    {
        offSeen = 0;
        allOff();
        Serial.println(F("OK: off"));
        return true;
    }
    offSeen = c == 'O' ? 1 : c == 'F' && (offSeen == 1 || offSeen == 2) ? offSeen + 1 : 0;
    return false;
}

static void handleLine(char *line, bool stale)
{
    char *arg[3];
    uint8_t n = 0;
    for (char *t = strtok(line, " "); t; t = strtok(nullptr, " "))
    {
        if (n == 3)
        {
            Serial.println(F("ERR: too many arguments"));
            return;
        }
        arg[n++] = t;
    }
    long ch, d;
    float c;
    if (stale)
        Serial.println(F("ERR: STALE, send it again"));
    else if (n == 3 && !strcmp(arg[0], "SET") && bsc::parseLong(arg[1], 1, CHANNELS, &ch) &&
             bsc::parseLong(arg[2], 0, 255, &d))
    {
        if (d && estop.asserted())
            Serial.println(F("ERR: ESTOP"));
        else if (d > cap)
            Serial.println(F("ERR: above the cap"));
        else
        {
            drive(ch - 1, dutyFloor(d));
            // A warming LED loses light for minutes, so a reading taken now drifts.
            Serial.print(F("OK: duty "));
            Serial.print(duty[ch - 1]);
            Serial.println(duty[ch - 1] ? F(", wait until pd is steady") : F(""));
        }
    }
    else if (n == 2 && !strcmp(arg[0], "AMBIENT") && bsc::parseFloat(arg[1], -40, 125, &c))
    {
        setAmbient(c);
        Serial.print(F("OK: cap "));
        Serial.println(cap);
    }
    else if (n)
        Serial.println(F("ERR: SET <1-4> <0-255> | AMBIENT <C> | OFF"));
}

static char line[24];
static uint8_t lineLen = 0;    // stops at sizeof line, which marks a line too long
static bool rxOverrun = false; // dropping input until the line is idle
static uint8_t rxOld = 0;      // unread bytes from before the last e-stop release
static bool rxStale = false;   // the line in hand has a byte from before it

// A line begun before an e-stop, or while it lasted, must not run after it: the
// LEDs come on again only by a new command.
static void pollStale()
{
    static uint8_t stops = 0;
    if (estop.asserted() || estop.count() == stops)
        return;
    stops = estop.count();
    rxOld = Serial.available();
    rxStale = lineLen > 0;
}

// A full receive buffer may have lost bytes, and what is left can join up into
// a command that was never sent: a higher duty, or a lower ambient, which
// raises the cap. So nothing from before the line has been idle for RX_IDLE_MS
// is used. The lost bytes may have been an OFF, so the LEDs go off, or a warmer
// AMBIENT, so the cap goes back to the default's unless it is lower already. The
// core gives no sign of a loss, but the buffer stays full until it is read, so this
// runs every pass, whatever else holds commands back.
static void pollOverrun(uint32_t now)
{
    static uint32_t lastRx = 0;
    if (!rxOverrun)
    {
        if (Serial.available() < SERIAL_RX_BUFFER_SIZE - 1)
            return;
        rxOverrun = true;
        lineLen = 0;
        rxStale = false;
        allOff();
        if (cap > dutyCap(DEFAULT_AMBIENT_C))
            setAmbient(DEFAULT_AMBIENT_C);
        Serial.println(F("ERR: OVERRUN, LEDs off"));
    }
    while (Serial.available())
    {
        Serial.read();
        lastRx = now;
    }
    if (now - lastRx >= RX_IDLE_MS)
    {
        rxOverrun = false;
        rxOld = 0; // those were dropped with the rest
    }
}

// Half a line would wait for ever: its rest, or just a line end, would run it hours
// later. So it is dropped once it has waited for RX_LINE_MS, also if nothing more comes.
// Only an OFF at its end counts, and half an OFF with its rest. n is how many bytes wait:
// asked again, a byte that came in between would be read without this check.
static bool dropCut(int n, uint32_t now)
{
    static uint32_t lastByte = 0;
    const bool cut = !n && lineLen && now - lastByte >= RX_LINE_MS;
    if (n || cut)
        lastByte = now;
    if (!cut)
        return false;
    lineLen = 0;
    rxStale = false;
    if (offSeen == 3)
        takeOff('\n');
    else
        Serial.println(F("ERR: line cut, send it again"));
    return true;
}

// At most one line per loop pass.
static void pollSerial(uint32_t now)
{
    int n = Serial.available();
    if (dropCut(n, now))
        return;
    while (n--)
    {
        const char c = Serial.read();
        if (rxOld)
        {
            rxOld--;
            rxStale = true;
        }
        if (takeOff(c))
        {
            lineLen = 0;
            rxStale = false;
            return;
        }
        if (c == '\r')
            continue;
        if (c == '\0')
            lineLen = sizeof line; // it would end the line early
        if (c != '\n')
        {
            if (lineLen < sizeof line)
                line[lineLen++] = c;
            continue;
        }
        const bool fits = lineLen < sizeof line, stale = rxStale && lineLen;
        if (fits)
            line[lineLen] = '\0';
        lineLen = 0;
        rxStale = false;
        if (fits)
            handleLine(line, stale);
        else
            Serial.println(stale ? F("ERR: STALE, send it again") : F("ERR: line too long"));
        return;
    }
}

// At most 58 characters, so it fits the empty transmit buffer.
static void printState()
{
    Serial.print(F("ST estop:"));
    Serial.print(estop.asserted() ? 1 : 0);
    Serial.print(F(" cap:"));
    Serial.print(cap);
    Serial.print(F(" led:"));
    for (uint8_t ch = 0; ch < CHANNELS; ch++)
    {
        Serial.print(duty[ch]);
        if (ch < CHANNELS - 1)
            Serial.print(',');
    }
    Serial.print(F(" pd:"));
    Serial.print(analogRead(A0));
    Serial.print(',');
    Serial.println(analogRead(A1));
}

// At most 38 characters. A photodiode without a value says why: never a 0, never the
// end of a range.
static void printLight()
{
    Serial.print(F("LIGHT"));
    if (light.state(0) == LightAdc::None)
    {
        Serial.println(F(" no converter"));
        return;
    }
    Serial.print(F(" uA"));
    for (uint8_t ch = 0; ch < 2; ch++)
    {
        Serial.print(ch ? F(" 2:") : F(" 1:"));
        if (light.state(ch) != LightAdc::Ok)
        {
            Serial.print(light.state(ch) == LightAdc::Bright ? F("too bright") : F("wait"));
            continue;
        }
        const int32_t v = light.tenthsNa(ch);
        const uint32_t size = v < 0 ? -v : v;
        char digits[5];
        uint16_t rest = size % 10000;
        for (uint8_t i = 4; i--; rest /= 10)
            digits[i] = '0' + rest % 10;
        digits[4] = '\0';
        if (v < 0)
            Serial.print('-');
        Serial.print(size / 10000);
        Serial.print('.');
        Serial.print(digits);
    }
    Serial.println();
}

void setup()
{
    // The flag of a watchdog reset keeps the watchdog on, at 16 ms, whatever
    // wdt_disable() does. Without a bootloader nothing else clears it.
    MCUSR = 0;
    wdt_disable();
    for (uint8_t ch = 0; ch < CHANNELS; ch++)
    {
        digitalWrite(PWM_PIN[ch], LOW);
        pinMode(PWM_PIN[ch], OUTPUT);
    }
    setAmbient(DEFAULT_AMBIENT_C);
    estop.begin();
    statusLed.begin();
    statusLed.set(bsc::StatusLed::Boot);
    Serial.begin(115200);
    bsc::bootWait(estop, 1000, onEstop); // on the core's clock, so before the PWM
    pwmBegin();
    wdt_enable(WDTO_1S);
}

void loop()
{
    wdt_reset();
    const uint32_t now = ledClock.update(millis());
    onEstop(estop.poll(now));
    statusLed.set(bsc::StatusLed::stateFor(estop.asserted(), false));
    pollStale();
    pollOverrun(now);
    // A pass that talks to U9 does nothing else, so that the next look at the stop comes soon.
    if (light.poll(now))
        return;

    // One line per pass, once the last has gone out, so printing never waits.
    if (Serial.availableForWrite() < SERIAL_TX_BUFFER_SIZE - 1)
        return;
    static uint32_t lastPrint = 0;
    static bool lightNext = false;
    if (now - lastPrint >= PRINT_MS)
    {
        lastPrint = now;
        printState();
        lightNext = true;
    }
    else if (lightNext)
    {
        lightNext = false;
        printLight();
    }
    else if (!rxOverrun)
        pollSerial(now);
}
