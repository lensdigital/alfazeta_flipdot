# FlipDot Library

Arduino library for **XY5 flip-dot panels** over RS-485 (serial) and UDP (LAN).

## Supported Hardware

| Board | Transport | Notes |
|-------|-----------|-------|
| Arduino Nano / Uno | RS-485 via HardwareSerial | Shares USB serial – see SoftwareSerial example |
| Arduino Nano / Uno | RS-485 via SoftwareSerial | Frees USB for Serial Monitor debugging |
| ESP32 / ESP32-S3 Nano | RS-485 via any HardwareSerial | Pick any two GPIOs for TX/RX |
| ESP32 / ESP32-S3 Nano | WiFi UDP | For panels with LAN controller |

## Supported Panel Sizes

- **7×7** (7 columns × 7 rows)
- **7×14** (14 columns × 7 rows)
- **7×28** (28 columns × 7 rows)

## Wiring: Arduino Nano → MAX485 Module → Panel

```
Arduino Nano          MAX485 Module          Flip-Dot Panel
────────────          ─────────────          ──────────────
  5V  ──────────────► VCC
  GND ──────────────► GND
  D1 (TX) ──────────► DI
  D0 (RX) ◄──────────  RO
  D2  ──────────────► DE ─┐                  
                      RE ─┘  (wire together)
                      A  ──────────────────► A (+)
                      B  ──────────────────► B (-)
```

### Option: Tie DE+RE to VCC (transmit-only, no GPIO needed)

If you only transmit (no reading from panel), you can tie DE and RE
directly to VCC instead of using a GPIO pin. Pass `-1` as the `dePin`:

```cpp
FlipDotSerial transport(Serial, 57600, -1);  // DE+RE hardwired to VCC
```

### SoftwareSerial Wiring (keeps USB free for debugging)

```
Arduino Nano          MAX485 Module
────────────          ─────────────
  5V  ──────────────► VCC
  GND ──────────────► GND
  D4 (SS TX) ───────► DI
  D3 (SS RX) ◄─────── RO
  D2  ──────────────► DE + RE (wired together)
```

## Wiring: ESP32-S3 Nano → MAX485 Module → Panel

**WARNING: Do NOT use GPIO43/GPIO44 (D0/D1) for RS-485 — those are the USB
serial pins on most ESP32-S3 Nano boards.  Using them will kill USB and
require manual bootloader recovery.**

**NOTE: The Arduino Nano ESP32 board definition remaps pin numbers.  Always
use `D2`, `D3`, etc. — not raw GPIO numbers like 5, 6, 7.**

The library provides safe defaults via `FLIPDOT_TX_PIN`, `FLIPDOT_RX_PIN`,
and `FLIPDOT_DE_PIN` (D2, D3, D4).  Override them with `#define`
before `#include <FlipDot.h>` if you wired differently.

```
ESP32-S3 Nano         MAX485 Module          Flip-Dot Panel
─────────────         ─────────────          ──────────────
  VBUS (5V)  ────────► VCC
  GND ──────────────► GND
  D2 (TX) ──────────► DI
  D3 (RX) ◄────────── RO
  D4  ──────────────► DE + RE
                      A  ──────────────────► A (+)
                      B  ──────────────────► B (-)
```

### RS-485 Modules with TXD/RXD Labels

Some RS-485 modules (typically auto-direction, no DE/RE pins) label their
data pins as **TXD** and **RXD** instead of DI and RO.  The naming is from the
bus perspective:

- **TXD** = data coming FROM the RS-485 bus TO you (equivalent to RO) → connect to **your RX pin**
- **RXD** = data going FROM you TO the RS-485 bus (equivalent to DI) → connect to **your TX pin**

```
ESP32-S3 Nano         Auto-Direction Module  Flip-Dot Panel
─────────────         ─────────────────────  ──────────────
  VBUS (5V)  ────────► VCC
  GND ──────────────► GND
  D2 (TX) ──────────► RXD
  D3 (RX) ◄────────── TXD
                      A  ──────────────────► A (+)
                      B  ──────────────────► B (-)
```

Since these modules have no DE/RE pin, pass `-1`:

```cpp
FlipDotSerial transport(Serial1, 57600, -1);
```

## Installation

1. Download or clone this repository.
2. Copy the `FlipDot` folder into your Arduino `libraries/` folder:
   - **Windows:** `Documents\Arduino\libraries\FlipDot\`
   - **macOS:** `~/Documents/Arduino/libraries/FlipDot/`
   - **Linux:** `~/Arduino/libraries/FlipDot/`
3. Restart the Arduino IDE.  The library and examples appear under
   **Sketch → Include Library → FlipDot**.

## Quick Start

```cpp
#include <FlipDot.h>

FlipDotSerial transport(Serial, 57600, 2);        // DE pin = D2
FlipDot panel(&transport, PANEL_7x28, 0xFF);      // broadcast address

void setup() {
    panel.begin();
    panel.allBright();   delay(500);
    panel.allDark();     delay(500);

    panel.clear();
    panel.drawString("Hi", 0);
    panel.show();
}

void loop() {
    static int16_t pos = 28;
    if (!panel.scrollStep("HELLO WORLD", pos))
        pos = 28;
    delay(100);
}
```

## API Reference

### Construction

```cpp
FlipDotSerial transport(serialPort, baud, dePin);
FlipDotUDP    transport(ipAddress, port);       // ESP32 only
FlipDot       panel(&transport, panelSize, address);
```

### Core Methods

| Method | Description |
|--------|-------------|
| `begin()` | Initialise transport and clear buffer |
| `show()` | Send buffer to panel (with refresh) |
| `stage()` | Send buffer without refresh (call `refreshAll()` later) |
| `refreshAll()` | Broadcast refresh command |
| `clear()` | Set all dots dark in buffer |
| `fill()` | Set all dots bright in buffer |

### Drawing

| Method | Description |
|--------|-------------|
| `setPixel(x, y, on)` | Set a single pixel (x=col, y=row, 0-indexed) |
| `getPixel(x, y)` | Read back a pixel from the buffer |
| `setColumn(col, val)` | Set a raw column byte (bits 0-6 = rows) |
| `invert()` | Invert all pixels in the buffer |

### Text & Fonts

| Method | Description |
|--------|-------------|
| `setFont(font)` | Select the active font (see table below) |
| `getFont()` | Get the currently active font ID |
| `drawChar(c, x)` | Draw one character at column x; returns columns used |
| `drawString(str, x)` | Draw a string starting at column x |
| `stringWidth(str)` | Get pixel width of a string |
| `scrollStep(str, pos)` | Scroll text; returns false when fully off-screen |

#### Built-in Fonts

All fonts are 5×7 pixels, full ASCII 32–126.  The default font is used
automatically; call `setFont()` to switch at any time.

| Constant | Style | Description |
|----------|-------|-------------|
| `FONT_DEFAULT_ID` | Standard | Clean, general-purpose (the original) |
| `FONT_BOLD_ID` | Bold | Thick 2px strokes, heavy weight, high visibility |
| `FONT_THIN_ID` | Thin | Single-pixel strokes, light and airy |
| `FONT_ROUND_ID` | Rounded | Softer curves, diagonal corners on O, C, D, G |
| `FONT_BLOCKY_ID` | Blocky | Pixel-art / retro, rectangular and chunky |

```cpp
panel.setFont(FONT_BOLD_ID);
panel.clear();
panel.drawString("Hi", 0);
panel.show();
```

You can switch fonts at any point, even between draws in the same frame.

### Convenience

| Method | Description |
|--------|-------------|
| `allBright()` | Fill + show |
| `allDark()` | Clear + show |
| `setAddress(addr)` | Change panel address at runtime |
| `buffer()` | Direct pointer to the column buffer |
| `columns()` | Panel width (7, 14, or 28) |

## Panel DIP Switch Settings

Refer to your panel's documentation.  Common factory defaults:

- **Baud rate (speed):** SW1=OFF, SW2=ON, SW3=ON → 57600
- **Address = 1:** SW1=ON, SW2-8=OFF

The library defaults to broadcast address `0xFF`, which reaches all panels
regardless of their address setting.

## Protocol Details

### Serial Frame

```
0x80 | Command | Address | Data[0..N-1] | 0x8F
```

| Command | Data bytes | Refresh | Panel |
|---------|-----------|---------|-------|
| 0x87 | 7 | Yes | 7×7 |
| 0x92 | 14 | Yes | 7×14 |
| 0x93 | 14 | No | 7×14 |
| 0x83 | 28 | Yes | 7×28 |
| 0x84 | 28 | No | 7×28 |
| 0x82 | 0 | Yes (all) | Broadcast refresh |

### Data Encoding

Each byte represents one column of 7 dots:
- Bit 0 (LSB) = top dot
- Bit 6 = bottom dot
- Bit 7 = ignored (keep 0)

`0x7F` = all 7 dots ON, `0x00` = all dots OFF.

## License

MIT
