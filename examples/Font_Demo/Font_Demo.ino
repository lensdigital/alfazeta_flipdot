/*
 * FlipDot – Font Demo (7×28 panel)
 *
 * Cycles through all 5 built-in fonts, showing "Hello" then scrolling
 * the font name across the display.
 *
 * Wiring: same as Basic_Test example.
 */

#include <FlipDot.h>

#define DE_PIN  2
#define BAUD    57600

FlipDotSerial transport(Serial, BAUD, DE_PIN);
FlipDot       panel(&transport, PANEL_7x28, 0xFF);

struct FontInfo {
    FlipDotFont id;
    const char *name;
};

const FontInfo fonts[] = {
    { FONT_DEFAULT_ID, "DEFAULT" },
    { FONT_BOLD_ID,    "BOLD"    },
    { FONT_THIN_ID,    "THIN"    },
    { FONT_ROUND_ID,   "ROUND"   },
    { FONT_BLOCKY_ID,  "BLOCKY"  },
};
const uint8_t NUM_FONTS = sizeof(fonts) / sizeof(fonts[0]);

void setup()
{
    panel.begin();
    delay(500);
}

void loop()
{
    for (uint8_t f = 0; f < NUM_FONTS; f++) {
        panel.setFont(fonts[f].id);

        // Show "Hello" centered for 2 seconds
        panel.clear();
        panel.drawString("Hello", 0);
        panel.show();
        delay(2000);

        // Scroll the font name across
        int16_t pos = panel.columns();
        while (panel.scrollStep(fonts[f].name, pos)) {
            delay(80);
        }
        delay(500);
    }
}
