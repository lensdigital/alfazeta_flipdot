/*
 * FlipDot – Basic Test (Arduino Nano)
 *
 * Wiring (MAX485 module):
 *   VCC  → 5V
 *   GND  → GND
 *   DI   → TX (D1)           Nano serial transmit → module data input
 *   RO   → RX (D0)           Module receive out → Nano serial receive
 *   DE   → D2 (or tie to 5V) Driver enable
 *   RE   → D2 (or tie to 5V) Receiver enable (active-low, HIGH = RX off)
 *   A/+  → Panel A
 *   B/-  → Panel B
 *
 * NOTE: Because this uses the hardware Serial (D0/D1), you cannot use the
 * Serial Monitor at the same time.  Disconnect DI from D1 before uploading.
 *
 * Panel DIP switches (factory example):
 *   Speed: SW1=OFF, SW2=ON, SW3=ON  →  57600 baud
 *   Address: SW1=ON, SW2-8=OFF       →  address 1
 *
 * This sketch sends to broadcast address 0xFF so any panel will respond.
 */

#include <FlipDot.h>

// -- Configuration --------------------------------------------------------
#define DE_PIN  2           // GPIO controlling DE+RE on MAX485. Use -1 if
                            // you've wired DE+RE permanently to VCC.
#define BAUD    57600
#define PANEL   PANEL_7x28  // Change to PANEL_7x14 or PANEL_7x7 as needed

// -- Objects --------------------------------------------------------------
FlipDotSerial transport(Serial, BAUD, DE_PIN);
FlipDot       panel(&transport, PANEL, 0xFF);  // 0xFF = broadcast

void setup()
{
    panel.begin();
    delay(500);

    // 1) Flash all bright / all dark a few times
    for (int i = 0; i < 3; i++) {
        panel.allBright();
        delay(500);
        panel.allDark();
        delay(500);
    }

    // 2) Walk a single bright column across the panel
    for (uint8_t col = 0; col < panel.columns(); col++) {
        panel.clear();
        panel.setColumn(col, 0x7F);   // all 7 rows ON in this column
        panel.show();
        delay(80);
    }

    // 3) Set individual pixels: draw a diagonal line
    panel.clear();
    for (uint8_t i = 0; i < 7 && i < panel.columns(); i++) {
        panel.setPixel(i, i, true);
    }
    panel.show();
    delay(2000);
}

void loop()
{
    // 4) Continuously scroll "HELLO WORLD" across the panel
    static int16_t scrollPos = panel.columns();
    const char *msg = "HELLO WORLD";

    if (!panel.scrollStep(msg, scrollPos)) {
        scrollPos = panel.columns();   // restart when done
    }
    delay(100);
}
