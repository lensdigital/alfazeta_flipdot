/*
 * FlipDot – ESP32-S3 Nano Example
 *
 * Demonstrates both RS-485 serial AND WiFi UDP control.
 * Comment/uncomment sections to choose your transport.
 *
 * ── RS-485 Wiring (ESP32-S3 Nano → MAX485 module) ──
 *   3V3 or 5V → VCC   (check your module – many accept 3.3V)
 *   GND       → GND
 *   D2/GPIO5  → DI    (Serial1 TX)
 *   D3/GPIO6  → RO    (Serial1 RX)
 *   D4/GPIO7  → DE + RE (directly wired together)
 *   A/+       → Panel A
 *   B/-       → Panel B
 *
 * WARNING: Do NOT use GPIO43/GPIO44 (D0/D1) — those are the USB
 *          serial pins on most ESP32-S3 Nano boards.  Using them
 *          for RS-485 will kill the USB connection and brick the
 *          board until you manually enter bootloader mode.
 *
 * ── WiFi UDP ──
 *   No RS-485 module needed.  Panel must have a LAN controller.
 *   Set the panel's IP/port using the manufacturer's tool.
 */

#include <FlipDot.h>

// =====================================================================
//  CHOOSE YOUR TRANSPORT  (uncomment ONE section)
// =====================================================================

// ── Option A: RS-485 Serial ─────────────────────────────────────────
#define USE_SERIAL_TRANSPORT

#ifdef USE_SERIAL_TRANSPORT
  // Uses safe defaults from FlipDot.h (FLIPDOT_TX_PIN, FLIPDOT_RX_PIN, FLIPDOT_DE_PIN)
  // Override here if you wired differently:
  // #define FLIPDOT_TX_PIN  5
  // #define FLIPDOT_RX_PIN  6
  // #define FLIPDOT_DE_PIN  7
  #define BAUD  57600

  // Use Serial1 so Serial0 (USB) stays free for debugging
  FlipDotSerial transport(Serial1, BAUD, FLIPDOT_DE_PIN);
#endif

// ── Option B: WiFi UDP ──────────────────────────────────────────────
// #define USE_UDP_TRANSPORT

#ifdef USE_UDP_TRANSPORT
  #include <WiFi.h>
  const char *WIFI_SSID = "YourNetwork";
  const char *WIFI_PASS = "YourPassword";
  IPAddress   PANEL_IP(192, 168, 1, 100);   // set to your panel's IP
  uint16_t    PANEL_PORT = 1234;             // set to your panel's port

  FlipDotUDP transport(PANEL_IP, PANEL_PORT);
#endif

// =====================================================================

#define PANEL  PANEL_7x28   // Change to PANEL_7x14 or PANEL_7x7

FlipDot panel(&transport, PANEL, 0xFF);

int16_t scrollPos;
const char *msg = "ESP32-S3 FLIPDOT";

void setup()
{
    Serial.begin(115200);
    Serial.println(F("FlipDot ESP32-S3 Demo"));

#ifdef USE_SERIAL_TRANSPORT
    Serial1.begin(BAUD, SERIAL_8N1, FLIPDOT_RX_PIN, FLIPDOT_TX_PIN);
    transport.beginManual();
#endif

#ifdef USE_UDP_TRANSPORT
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("Connecting to WiFi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println(" connected!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
#endif

    panel.begin();
    delay(500);

    // Quick self-test
    panel.allBright();
    delay(500);
    panel.allDark();
    delay(500);

    // Draw static text "Hi" (fits on any panel >= 14 columns)
    panel.clear();
    panel.drawString("Hi", 0);
    panel.show();
    delay(2000);

    scrollPos = panel.columns();
}

void loop()
{
    if (!panel.scrollStep(msg, scrollPos)) {
        scrollPos = panel.columns();
        delay(500);
    }
    delay(80);
}
