/*
 * FlipDot – Text Scroll Demo (Arduino Nano with SoftwareSerial)
 *
 * This example uses SoftwareSerial so the hardware Serial (USB) remains
 * available for debugging via the Serial Monitor.
 *
 * Wiring (MAX485 module):
 *   VCC  → 5V
 *   GND  → GND
 *   DI   → D4  (SoftwareSerial TX)
 *   RO   → D3  (SoftwareSerial RX – not used but wired for completeness)
 *   DE   → D2
 *   RE   → D2  (directly wired to DE)
 *   A/+  → Panel A
 *   B/-  → Panel B
 */

#include <FlipDot.h>
#include <SoftwareSerial.h>

#define SS_RX   3
#define SS_TX   4
#define DE_PIN  2
#define BAUD    57600
#define PANEL   PANEL_7x28

SoftwareSerial  mySerial(SS_RX, SS_TX);
FlipDotSerial   transport(mySerial, BAUD, DE_PIN);
FlipDot         panel(&transport, PANEL, 0xFF);

const char *messages[] = {
    "HELLO WORLD",
    "FLIP DOT PANEL",
    "ARDUINO NANO",
    "12:34:56",
};
const uint8_t NUM_MESSAGES = sizeof(messages) / sizeof(messages[0]);
uint8_t currentMsg = 0;
int16_t scrollPos;

void setup()
{
    Serial.begin(115200);
    Serial.println(F("FlipDot Text Scroll Demo"));

    mySerial.begin(BAUD);
    transport.beginManual();   // we already called mySerial.begin()
    panel.begin();

    scrollPos = panel.columns();
    Serial.print(F("Scrolling: "));
    Serial.println(messages[currentMsg]);
}

void loop()
{
    if (!panel.scrollStep(messages[currentMsg], scrollPos)) {
        // Current message finished – advance to next
        currentMsg = (currentMsg + 1) % NUM_MESSAGES;
        scrollPos = panel.columns();

        Serial.print(F("Scrolling: "));
        Serial.println(messages[currentMsg]);

        delay(500);   // brief pause between messages
    }
    delay(80);  // scroll speed
}
