/*
 * FlipDot.cpp – implementation
 */

#include "FlipDot.h"
#include "FlipDotFonts.h"
#include <string.h>

// ═════════════════════════════════════════════════════════════════════════════
//  FlipDotSerial
// ═════════════════════════════════════════════════════════════════════════════

FlipDotSerial::FlipDotSerial(Stream &serial, uint32_t baud, int8_t dePin)
    : _serial(serial), _baud(baud), _dePin(dePin), _isHardware(false)
{
    // Detect HardwareSerial so begin() can call .begin(baud)
#if defined(ARDUINO_ARCH_AVR)
    if (&serial == &Serial)  _isHardware = true;
  #ifdef HAVE_HWSERIAL1
    if (&serial == &Serial1) _isHardware = true;
  #endif
#elif defined(ESP32)
    _isHardware = true;  // ESP32 Serial objects are always HardwareSerial
#endif
}

void FlipDotSerial::begin()
{
    if (_dePin >= 0) {
        pinMode(_dePin, OUTPUT);
        digitalWrite(_dePin, LOW);
    }
    if (_isHardware) {
        ((HardwareSerial &)_serial).begin(_baud);
    }
}

void FlipDotSerial::beginManual()
{
    // User already called .begin() on their serial port
    if (_dePin >= 0) {
        pinMode(_dePin, OUTPUT);
        digitalWrite(_dePin, LOW);
    }
}

void FlipDotSerial::send(const uint8_t *buf, size_t len)
{
    if (_dePin >= 0) digitalWrite(_dePin, HIGH);   // enable TX

    _serial.write(buf, len);
    _serial.flush();                                // wait for TX complete

    if (_dePin >= 0) digitalWrite(_dePin, LOW);    // back to RX
}

// ═════════════════════════════════════════════════════════════════════════════
//  FlipDotUDP   (ESP32 / ESP8266 only)
// ═════════════════════════════════════════════════════════════════════════════

#if defined(ESP32) || defined(ESP8266)

FlipDotUDP::FlipDotUDP(IPAddress ip, uint16_t port)
    : _ip(ip), _port(port)
{
    _reqId[0] = _reqId[1] = _reqId[2] = _reqId[3] = 0xAA;
}

void FlipDotUDP::begin()
{
    _udp.begin(0);  // bind any local port
}

void FlipDotUDP::setRequestId(uint8_t id0, uint8_t id1, uint8_t id2, uint8_t id3)
{
    _reqId[0] = id0; _reqId[1] = id1;
    _reqId[2] = id2; _reqId[3] = id3;
}

void FlipDotUDP::send(const uint8_t *pixData, size_t dataLen)
{
    // Build the UDP frame:
    // [0x66][reqId x4][pixCmd 0x92][pixLen][data...][padding to 255 total][CRC16 x2]
    //
    // "Together with [pix command] and [pix data length] there must be a total
    //  of 255 bytes" – so pixCmd(1) + pixLen(1) + payload(253) = 255.
    // Total before CRC: 1 + 4 + 255 = 260.  With CRC: 262.

    const size_t PIX_BLOCK   = 255;   // pixCmd + pixLen + payloadBytes
    const size_t PAYLOAD     = PIX_BLOCK - 2;  // 253
    const size_t FRAME_NOCRC = 1 + 4 + PIX_BLOCK;  // 260
    const size_t FRAME_TOTAL = FRAME_NOCRC + 2;     // 262

    uint8_t frame[FRAME_TOTAL];
    memset(frame, 0, FRAME_TOTAL);

    frame[0] = 0x66;
    memcpy(&frame[1], _reqId, 4);
    frame[5] = 0x92;                        // show immediately
    frame[6] = (uint8_t)dataLen;

    size_t copyLen = dataLen < PAYLOAD ? dataLen : PAYLOAD;
    memcpy(&frame[7], pixData, copyLen);
    // rest is already zeroed (padding)

    // CRC over bytes 0..259 (FRAME_NOCRC)
    uint16_t crc = _crcCCITT(frame, FRAME_NOCRC);
    // "bytes swapped in place like in Modbus" => low byte first
    frame[FRAME_NOCRC]     = (uint8_t)(crc & 0xFF);
    frame[FRAME_NOCRC + 1] = (uint8_t)(crc >> 8);

    _udp.beginPacket(_ip, _port);
    _udp.write(frame, FRAME_TOTAL);
    _udp.endPacket();
}

uint16_t FlipDotUDP::_crcCCITT(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x8000)
                crc = (crc << 1) ^ 0x1021;
            else
                crc <<= 1;
        }
    }
    return crc;
}

#endif  // ESP32 || ESP8266

// ═════════════════════════════════════════════════════════════════════════════
//  FlipDot – main driver
// ═════════════════════════════════════════════════════════════════════════════

FlipDot::FlipDot(FlipDotTransport *transport, FlipDotSize panelSize,
                 uint8_t address)
    : _transport(transport), _size(panelSize), _addr(address),
      _fontId(FONT_DEFAULT_ID), _fontWidth(5), _fontMaxWidth(5),
      _fontRaw((const uint8_t *)FONT_DEFAULT), _fontWidths(NULL)
{
    memset(_buf, 0, sizeof(_buf));
}

void FlipDot::begin()
{
    _transport->begin();
    clear();
}

// ── Low-level frame sending ─────────────────────────────────────────────────

void FlipDot::_sendFrame(uint8_t cmd)
{
    // Serial frame:  0x80 | cmd | addr | data[0..N-1] | 0x8F
    uint8_t frame[2 + 1 + 1 + 28 + 1];  // max size for 7x28
    uint8_t n = (uint8_t)_size;

    frame[0] = 0x80;
    frame[1] = cmd;
    frame[2] = _addr;
    memcpy(&frame[3], _buf, n);
    frame[3 + n] = 0x8F;

    _transport->send(frame, 3 + n + 1);
}

void FlipDot::show()
{
    switch (_size) {
        case PANEL_7x7:  _sendFrame(0x87); break;
        case PANEL_7x14: _sendFrame(0x92); break;
        case PANEL_7x28: _sendFrame(0x83); break;
    }
}

void FlipDot::stage()
{
    switch (_size) {
        case PANEL_7x7:  _sendFrame(0x87); break;   // 7x7 doesn't support no-refresh
        case PANEL_7x14: _sendFrame(0x93); break;
        case PANEL_7x28: _sendFrame(0x84); break;
    }
}

void FlipDot::refreshAll()
{
    uint8_t frame[] = { 0x80, 0x82, _addr, 0x8F };
    _transport->send(frame, sizeof(frame));
}

uint8_t *FlipDot::buffer()              { return _buf; }
const uint8_t *FlipDot::buffer() const  { return _buf; }
uint8_t FlipDot::columns() const        { return (uint8_t)_size; }

// ── Drawing helpers ─────────────────────────────────────────────────────────

void FlipDot::clear()           { memset(_buf, 0x00, _size); }
void FlipDot::fill()            { memset(_buf, 0x7F, _size); }

void FlipDot::setPixel(uint8_t x, uint8_t y, bool value)
{
    if (x >= _size || y >= 7) return;
    if (value)
        _buf[x] |=  (1 << y);
    else
        _buf[x] &= ~(1 << y);
}

bool FlipDot::getPixel(uint8_t x, uint8_t y) const
{
    if (x >= _size || y >= 7) return false;
    return (_buf[x] >> y) & 1;
}

void FlipDot::invert()
{
    for (uint8_t i = 0; i < _size; i++)
        _buf[i] = (~_buf[i]) & 0x7F;
}

void FlipDot::setColumn(uint8_t col, uint8_t value)
{
    if (col < _size) _buf[col] = value & 0x7F;
}

void FlipDot::setAddress(uint8_t addr) { _addr = addr; }

void FlipDot::allBright() { fill(); show(); }
void FlipDot::allDark()   { clear(); show(); }

// ── Font selection ──────────────────────────────────────────────────────────

void FlipDot::setFont(FlipDotFont font)
{
    _fontId = font;
    _fontWidths = NULL;  // default: no per-char widths
    switch (font) {
        case FONT_BOLD_ID:    _fontRaw = (const uint8_t *)FONT_BOLD;    _fontWidth = 5; _fontMaxWidth = 5; break;
        case FONT_THIN_ID:    _fontRaw = (const uint8_t *)FONT_THIN;    _fontWidth = 5; _fontMaxWidth = 5; break;
        case FONT_ROUND_ID:   _fontRaw = (const uint8_t *)FONT_ROUND;   _fontWidth = 5; _fontMaxWidth = 5; break;
        case FONT_BLOCKY_ID:  _fontRaw = (const uint8_t *)FONT_BLOCKY;  _fontWidth = 5; _fontMaxWidth = 5; break;
        case FONT_COMPACT_ID:
            _fontRaw = (const uint8_t *)FONT_COMPACT;
            _fontWidth = 5;      // data stride: 5 bytes per char
            _fontMaxWidth = 5;
            _fontWidths = FONT_COMPACT_WIDTHS;  // per-char width table
            break;
        default:              _fontRaw = (const uint8_t *)FONT_DEFAULT;  _fontWidth = 5; _fontMaxWidth = 5; break;
    }
}

FlipDotFont FlipDot::getFont() const { return _fontId; }

// ── Text / font ─────────────────────────────────────────────────────────────

uint8_t FlipDot::_getCharWidth(uint8_t idx) const
{
    if (_fontWidths)
        return pgm_read_byte(&_fontWidths[idx]);
    return _fontWidth;
}

uint8_t FlipDot::drawChar(char c, uint8_t x)
{
    if (c < 32 || c > 126) c = 32;
    uint8_t idx = c - 32;
    uint8_t w = _getCharWidth(idx);
    uint8_t glyph[5];
    memcpy_P(glyph, _fontRaw + idx * _fontMaxWidth, w);

    for (uint8_t col = 0; col < w; col++) {
        int16_t dx = (int16_t)x + col;
        if (dx >= 0 && dx < _size)
            _buf[dx] = glyph[col] & 0x7F;
    }
    return w + 1;  // char width + 1 pixel spacing
}

uint16_t FlipDot::drawString(const char *str, int16_t x)
{
    uint16_t total = 0;
    while (*str) {
        if (*str < 32 || *str > 126) { str++; continue; }
        uint8_t idx = *str - 32;
        uint8_t w = _getCharWidth(idx);
        uint8_t glyph[5];
        memcpy_P(glyph, _fontRaw + idx * _fontMaxWidth, w);

        for (uint8_t col = 0; col < w; col++) {
            int16_t dx = x + total + col;
            if (dx >= 0 && dx < _size)
                _buf[dx] = glyph[col] & 0x7F;
        }
        total += w + 1;
        str++;
    }
    return total;
}

uint16_t FlipDot::stringWidth(const char *str) const
{
    uint16_t w = 0;
    while (*str) {
        if (*str < 32 || *str > 126) { str++; continue; }
        uint8_t idx = *str - 32;
        w += _getCharWidth(idx) + 1;
        str++;
    }
    if (w > 0) w--;  // no trailing space
    return w;
}

bool FlipDot::scrollStep(const char *str, int16_t &scrollPos)
{
    clear();
    drawString(str, scrollPos);
    show();
    scrollPos--;
    int16_t totalW = (int16_t)stringWidth(str);
    return (scrollPos > -totalW);
}


