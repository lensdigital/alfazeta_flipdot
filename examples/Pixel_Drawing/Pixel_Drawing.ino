/*
 * FlipDot – Pixel Drawing Demo (Arduino Nano)
 *
 * Same wiring as Basic_Test example.
 * Demonstrates setPixel(), getPixel(), invert(), and direct buffer access.
 */

#include <FlipDot.h>

#define DE_PIN  2
#define BAUD    57600
#define PANEL   PANEL_7x28

FlipDotSerial transport(Serial, BAUD, DE_PIN);
FlipDot       panel(&transport, PANEL, 0xFF);

void setup()
{
    panel.begin();
    delay(500);
}

void loop()
{
    // --- Pattern 1: checkerboard ---
    panel.clear();
    for (uint8_t x = 0; x < panel.columns(); x++)
        for (uint8_t y = 0; y < 7; y++)
            panel.setPixel(x, y, (x + y) & 1);
    panel.show();
    delay(2000);

    // --- Pattern 2: inverted checkerboard ---
    panel.invert();
    panel.show();
    delay(2000);

    // --- Pattern 3: border / frame ---
    panel.clear();
    for (uint8_t x = 0; x < panel.columns(); x++) {
        panel.setPixel(x, 0, true);              // top row
        panel.setPixel(x, 6, true);              // bottom row
    }
    for (uint8_t y = 0; y < 7; y++) {
        panel.setPixel(0, y, true);              // left column
        panel.setPixel(panel.columns()-1, y, true); // right column
    }
    panel.show();
    delay(2000);

    // --- Pattern 4: fill column by column ---
    panel.clear();
    for (uint8_t x = 0; x < panel.columns(); x++) {
        panel.setColumn(x, 0x7F);
        panel.show();
        delay(60);
    }
    delay(1000);

    // --- Pattern 5: random dots ---
    for (int frame = 0; frame < 20; frame++) {
        panel.clear();
        for (int i = 0; i < 30; i++) {
            panel.setPixel(random(panel.columns()), random(7), true);
        }
        panel.show();
        delay(200);
    }
}
