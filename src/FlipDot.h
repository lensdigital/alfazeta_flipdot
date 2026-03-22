/*
 * FlipDot.h - Driver for XY5 flip-dot panels over RS-485 / UDP
 *
 * Protocol reference:  "Flipdots display control protocols - October 2023"
 *
 * Serial frame:  0x80 | CMD | ADDR | DATA[0..N-1] | 0x8F
 *   CMD 0x83 = 28-byte data, refresh      (7x28 panel)
 *   CMD 0x84 = 28-byte data, no refresh   (7x28 panel)
 *   CMD 0x87 =  7-byte data, refresh      (7x7  panel)
 *   CMD 0x92 = 14-byte data, refresh      (7x14 panel)
 *   CMD 0x93 = 14-byte data, no refresh   (7x14 panel)
 *   CMD 0x82 = 0-byte  data, refresh all  (broadcast refresh)
 *
 * Each data byte = one 7-dot column.  bit0 = top dot, bit6 = bottom dot.
 *   Bit 7 is ignored by hardware – library keeps it 0.
 *
 * UDP frame (LAN panels):
 *   0x66 | reqID[4] | pixCmd | pixLen | data[pixLen] | padding[to 255] | CRC16[2]
 *   CRC = CRC-CCITT (0xFFFF), bytes swapped (low byte first, like Modbus).
 *
 * Supported boards:
 *   - Arduino Nano / Uno  (AVR)  – HardwareSerial or SoftwareSerial
 *   - ESP32 / ESP32-S3           – HardwareSerial on any GPIO, WiFi UDP
 */

#ifndef FLIPDOT_H
#define FLIPDOT_H

#include <Arduino.h>

// ── Safe default pins for ESP32 RS-485 ──────────────────────────────────────
//  GPIO43/44 are USB serial on most ESP32-S3 boards — using them for
//  RS-485 will kill USB and require manual bootloader recovery.
//  These defaults use D2/D3/D4 which are safe on Nano-form-factor boards.
//  NOTE: Arduino Nano ESP32 remaps pin numbers — use Dx constants, not GPIOx.
#if defined(ESP32)
  #ifndef FLIPDOT_TX_PIN
    #define FLIPDOT_TX_PIN   D2   // DI on RS-485 module
  #endif
  #ifndef FLIPDOT_RX_PIN
    #define FLIPDOT_RX_PIN   D3   // RO on RS-485 module
  #endif
  #ifndef FLIPDOT_DE_PIN
    #define FLIPDOT_DE_PIN   D4   // DE+RE on RS-485 module (-1 if auto-direction)
  #endif
#endif

// ── Font selection ───────────────────────────────────────────────────────────
enum FlipDotFont : uint8_t {
    FONT_DEFAULT_ID = 0,   // Standard clean font (the original) — 5×7
    FONT_BOLD_ID,          // Heavy / thick 2px strokes — 5×7
    FONT_THIN_ID,          // Minimal single-pixel strokes — 5×7
    FONT_ROUND_ID,         // Rounded corners, softer curves — 5×7
    FONT_BLOCKY_ID,        // Pixel-art / retro chunky — 5×7
    FONT_COMPACT_ID        // Compact 4×6, uppercase + digits + punctuation
};

// ── Panel sizes ──────────────────────────────────────────────────────────────
enum FlipDotSize : uint8_t {
    PANEL_7x7  = 7,
    PANEL_7x14 = 14,
    PANEL_7x28 = 28
};

// ── Transport interface (serial / UDP) ───────────────────────────────────────
class FlipDotTransport {
public:
    virtual ~FlipDotTransport() {}
    virtual void begin()                               = 0;
    virtual void send(const uint8_t *buf, size_t len)  = 0;
};

// ── Serial transport (works on any Stream: HardwareSerial, SoftwareSerial) ──
class FlipDotSerial : public FlipDotTransport {
public:
    /**
     * @param serial  Reference to a Stream (Serial, Serial1, SoftwareSerial…)
     * @param baud    Baud rate – 57600 is the factory default
     * @param dePin   GPIO driving DE+RE on the MAX485 module.
     *                Pass -1 to leave unmanaged (tie DE+RE to VCC).
     */
    FlipDotSerial(Stream &serial, uint32_t baud = 57600, int8_t dePin = -1);

    void begin() override;
    void send(const uint8_t *buf, size_t len) override;

    /* Call this in setup() if you need to call Serial.begin() yourself
       (e.g. SoftwareSerial).  The library will still manage DE pin. */
    void beginManual();

private:
    Stream  &_serial;
    uint32_t _baud;
    int8_t   _dePin;
    bool     _isHardware;  // true when _serial is a HardwareSerial instance
};

// ── UDP transport (ESP32 / WiFi-capable boards) ─────────────────────────────
#if defined(ESP32) || defined(ESP8266)
#include <WiFiUdp.h>

class FlipDotUDP : public FlipDotTransport {
public:
    /**
     * @param ip    Panel IP address (obtain via manufacturer tool / DHCP)
     * @param port  Panel UDP port
     */
    FlipDotUDP(IPAddress ip, uint16_t port);

    void begin() override;
    void send(const uint8_t *buf, size_t len) override;

    /* Set a 4-byte request ID (default 0xAA repeated) */
    void setRequestId(uint8_t id0, uint8_t id1, uint8_t id2, uint8_t id3);

private:
    IPAddress _ip;
    uint16_t  _port;
    WiFiUDP   _udp;
    uint8_t   _reqId[4];

    static uint16_t _crcCCITT(const uint8_t *data, size_t len);
};
#endif

// ── Main FlipDot driver ─────────────────────────────────────────────────────
class FlipDot {
public:
    /**
     * @param transport  Pointer to a FlipDotSerial or FlipDotUDP instance
     * @param panelSize  PANEL_7x7, PANEL_7x14, or PANEL_7x28
     * @param address    Panel address (DIP switch, 1-254). 0xFF = broadcast.
     */
    FlipDot(FlipDotTransport *transport, FlipDotSize panelSize,
            uint8_t address = 0xFF);

    /* Initialise transport */
    void begin();

    // ── Low-level ────────────────────────────────────────────────────────
    /* Send the frame buffer to the panel (with refresh) */
    void show();

    /* Send the frame buffer without refreshing the display.
       Follow with refreshAll() when ready. (Not supported on 7x7.) */
    void stage();

    /* Broadcast a refresh command (0x80 0x82 addr 0x8F) */
    void refreshAll();

    /* Direct access to the column buffer. columns() returns the width. */
    uint8_t       *buffer();
    const uint8_t *buffer() const;
    uint8_t        columns() const;

    // ── Drawing helpers ──────────────────────────────────────────────────
    /* Clear the frame buffer (all dots dark / off) */
    void clear();

    /* Fill the frame buffer (all dots bright / on) */
    void fill();

    /* Set a single pixel.  x = column (0 = left), y = row (0 = top).
       value: true = bright, false = dark. */
    void setPixel(uint8_t x, uint8_t y, bool value = true);

    /* Read back a single pixel */
    bool getPixel(uint8_t x, uint8_t y) const;

    /* Invert the whole frame buffer */
    void invert();

    /* Set a raw column byte (bits 0-6 = rows top-to-bottom) */
    void setColumn(uint8_t col, uint8_t value);

    // ── Text / font ─────────────────────────────────────────────────────
    /* Select the active font.  Default is FONT_DEFAULT_ID.
       Available: FONT_DEFAULT_ID, FONT_BOLD_ID, FONT_THIN_ID,
                  FONT_ROUND_ID, FONT_BLOCKY_ID */
    void setFont(FlipDotFont font);

    /* Get the currently active font */
    FlipDotFont getFont() const;

    /* Draw a single character at column position x.
       Returns the number of columns consumed (char width + 1 spacing). */
    uint8_t drawChar(char c, uint8_t x);

    /* Draw a string starting at column x.
       Returns total columns consumed. */
    uint16_t drawString(const char *str, int16_t x);

    /* Get the pixel width a string would occupy */
    uint16_t stringWidth(const char *str) const;

    // ── Animation helpers ────────────────────────────────────────────────
    /* Scroll a string across the display.  Call repeatedly from loop().
       Returns false when the text has fully scrolled off-screen.
       scrollPos should start at columns() and be decremented each call. */
    bool scrollStep(const char *str, int16_t &scrollPos);

    // ── Convenience ──────────────────────────────────────────────────────
    /* All dots bright, send immediately */
    void allBright();

    /* All dots dark, send immediately */
    void allDark();

    /* Change address at runtime */
    void setAddress(uint8_t addr);

private:
    FlipDotTransport *_transport;
    FlipDotSize       _size;
    uint8_t           _addr;
    uint8_t           _buf[28];   // max 28 columns for 7x28
    FlipDotFont       _fontId;
    uint8_t           _fontWidth;    // default columns per character (4 or 5)
    uint8_t           _fontMaxWidth; // max columns per character (for data stride)

    const uint8_t    *_fontRaw;      // raw pointer to font data in PROGMEM
    const uint8_t    *_fontWidths;   // per-char width table (NULL = all same width)

    void _sendFrame(uint8_t cmd);
    uint8_t _getCharWidth(uint8_t idx) const;
};

#endif // FLIPDOT_H
