/*
 * FlipDot Clock – 24h format HH:MM on a 7×28 panel
 *
 * Wiring: same as Basic_Test example (Nano + MAX485 on HW Serial).
 *
 * Time source: DS3231 RTC module over I2C.
 *   DS3231 SDA → A4
 *   DS3231 SCL → A5
 *   DS3231 VCC → 5V
 *   DS3231 GND → GND
 *
 * If you don't have an RTC, set USE_RTC to false below.
 * The clock will then count from 00:00 using millis() – good enough
 * for testing the display, but drifts over time.
 *
 * Layout on 28 columns:
 *   "HH:MM" using the library's 5×7 font with a narrow 1-column colon.
 *   H(5) + sp(1) + H(5) + sp(1) + :(1) + sp(1) + M(5) + sp(1) + M(5) = 26
 *   Centered: 1 column padding on left → starts at column 1.
 *
 * The colon blinks every second (on for 500ms, off for 500ms).
 */

#include <FlipDot.h>
#include <Wire.h>

// ── Configuration ────────────────────────────────────────────────────────────
#define DE_PIN    2
#define BAUD      57600
#define USE_RTC   true      // set false if no DS3231 connected
#define BLINK_COLON true    // colon blinks each second

// ── Objects ──────────────────────────────────────────────────────────────────
FlipDotSerial transport(Serial, BAUD, DE_PIN);
FlipDot       panel(&transport, PANEL_7x28, 0xFF);

// ── RTC helpers (DS3231 at address 0x68) ─────────────────────────────────────
#if USE_RTC
uint8_t bcd2dec(uint8_t val) { return (val >> 4) * 10 + (val & 0x0F); }
uint8_t dec2bcd(uint8_t val) { return ((val / 10) << 4) | (val % 10); }

void rtcRead(uint8_t &hours, uint8_t &minutes, uint8_t &seconds)
{
    Wire.beginTransmission(0x68);
    Wire.write(0x00);               // register 0 = seconds
    Wire.endTransmission();
    Wire.requestFrom((uint8_t)0x68, (uint8_t)3);
    seconds = bcd2dec(Wire.read() & 0x7F);
    minutes = bcd2dec(Wire.read());
    hours   = bcd2dec(Wire.read() & 0x3F);  // 24h mode
}

// Call once to set the RTC if it lost power.  Uncomment in setup() if needed.
void rtcSet(uint8_t hours, uint8_t minutes, uint8_t seconds)
{
    Wire.beginTransmission(0x68);
    Wire.write(0x00);
    Wire.write(dec2bcd(seconds));
    Wire.write(dec2bcd(minutes));
    Wire.write(dec2bcd(hours));
    Wire.endTransmission();
}
#endif

// ── Millis-based fallback clock ──────────────────────────────────────────────
uint8_t fakeH = 0, fakeM = 0, fakeS = 0;
unsigned long lastTick = 0;

void tickFakeClock()
{
    if (millis() - lastTick >= 1000) {
        lastTick += 1000;
        fakeS++;
        if (fakeS >= 60) { fakeS = 0; fakeM++; }
        if (fakeM >= 60) { fakeM = 0; fakeH++; }
        if (fakeH >= 24) { fakeH = 0; }
    }
}

// ── Drawing ──────────────────────────────────────────────────────────────────

// Draw a narrow colon (1 column wide): dots at rows 2 and 4
void drawColon(uint8_t x, bool visible)
{
    uint8_t val = visible ? ((1 << 2) | (1 << 4)) : 0x00;
    panel.setColumn(x, val);
}

// Draw "HH:MM" centered on the 28-column panel
void drawTime(uint8_t h, uint8_t m, bool colonOn)
{
    char buf[3];
    panel.clear();

    // Digit positions:  col 1, 7, 13(colon), 15, 21
    // H tens
    buf[0] = '0' + (h / 10);
    buf[1] = '\0';
    panel.drawString(buf, 1);

    // H units
    buf[0] = '0' + (h % 10);
    panel.drawString(buf, 7);

    // Colon at column 13
    drawColon(13, colonOn);

    // M tens
    buf[0] = '0' + (m / 10);
    panel.drawString(buf, 15);

    // M units
    buf[0] = '0' + (m % 10);
    panel.drawString(buf, 21);

    panel.show();
}

// ── Main ─────────────────────────────────────────────────────────────────────

uint8_t lastMin = 0xFF;   // force initial draw

void setup()
{
#if USE_RTC
    Wire.begin();
    // Uncomment the next line ONCE to set the RTC, then re-comment and upload:
    // rtcSet(14, 30, 0);   // set to 14:30:00
#endif

    panel.begin();
    delay(200);
    lastTick = millis();
}

void loop()
{
    uint8_t h, m, s;

#if USE_RTC
    rtcRead(h, m, s);
#else
    tickFakeClock();
    h = fakeH;  m = fakeM;  s = fakeS;
#endif

#if BLINK_COLON
    // Redraw every 500ms for colon blink
    bool colonOn = (millis() / 500) % 2 == 0;
    // Only send to panel if something changed (minute or colon state)
    static bool lastColon = true;
    if (m != lastMin || colonOn != lastColon) {
        drawTime(h, m, colonOn);
        lastMin    = m;
        lastColon  = colonOn;
    }
#else
    // Redraw only when the minute changes
    if (m != lastMin) {
        drawTime(h, m, true);
        lastMin = m;
    }
#endif

    delay(100);
}
