# TURBO RUSH: ESP32 OLED racing game with a Wi-Fi controller

TURBO RUSH is a pseudo-3D night racing game for an **ESP32 DevKit v1** with a **1.3" 128x64 OLED** (SH1106, or SSD1306 if you change one line).
You drive it from the browser on any **phone, tablet or laptop** connected to the same Wi-Fi. It still has the **web OTA** page for future updates.

(Run `make preview` in tools/sim to generate a gameplay GIF.)

## What's in the game

- Curving, hilly road (classic arcade-racer projection) with 3 lanes and rumble strips, drawn at about 30 fps.
- One lap covers 4 zones: **Coast** (palms), **Forest** (pines and hairpins), **City** (street lights, towers, billboards, a chicane) and **Canyon** (rocks and cacti). The skyline in the background changes with the zone.
- Traffic: sports cars, hatchbacks, vans and trucks. Cars change lanes, brake (their brake lights come on) and sometimes cut in front of you.
- **Time attack:** you start with 35 seconds. Each checkpoint banner adds time, but less each time you pass one. Each lap the traffic gets faster.
- **Nitro:** hold the button to boost. Grab the canisters on the road to refill it. While boosting you see flames, speed lines and a wider view.
- **Scoring:** you get points for distance, overtakes (with a combo up to x9), **CLOSE!** near misses, pickups and checkpoints.
- Crashing into a car or a roadside object shakes the screen, flashes it and throws sparks. Driving on the grass kicks up dust and bounces the car.
- Your **high score is saved in flash**, so it survives reboots.
- Screens: title with a self-driving demo, 3-2-1 countdown, pause, "no controller", and game over showing your score against your best.

## The controller page (`http://<ESP-IP>/`)

| Device | Steer | Gas | Brake | Nitro | Start / Pause |
|---|---|---|---|---|---|
| Phone / tablet | drag in the wheel area (it works like a floating joystick). The **TILT** button may also work | hold **GAS** | hold **BRAKE** | hold **NITRO** | **START / PAUSE** |
| Laptop keyboard | ← → or A D | ↑ or W | ↓ or S | Space / Shift | Enter / P / Esc |
| Gamepad (USB or Bluetooth, on the laptop) | left stick / d-pad | RT / A | LT / B | X / Y / bumpers | Start |

- The page connects over a **WebSocket on port 81**, which keeps latency low. If that doesn't work, it falls back to normal HTTP requests on its own.
- The page shows a **live dashboard**: speed, time, score, lap and nitro.
- It plays **engine sound** through the phone or laptop speaker, using simulated gear changes. It also plays sounds for crashes, checkpoints and pickups. On Android, the phone vibrates when you crash.
- Only one device drives at a time. If a second device opens the page, it takes over. The first device then shows a **TAKE CONTROL** button.
- If the controller disconnects during a race (for example, the phone screen locks), the game pauses itself.

## Setup

1. Install the **Arduino IDE**, then the **ESP32 board package** (Boards Manager, search "esp32" by Espressif; 2.x and 3.x both work).
2. In the Library Manager, install **U8g2** by olikraus. You don't need any other library.
3. Open `TurboRush/TurboRush.ino`. All the `.h` files open as tabs.
4. Check the settings at the top of `TurboRush.ino`:
   ```cpp
   const char* WIFI_SSID = "...";      // your Wi-Fi
   const char* WIFI_PASS = "...";
   #define OLED_SCL 21                 // same pins as your old sketch
   #define OLED_SDA 22
   ```
5. Board: **ESP32 Dev Module**. Upload.

**Updating over the air from your current Doom sketch:** in the Arduino IDE, choose **Sketch → Export Compiled Binary**. Then open `http://<old-IP>/ota` (login `admin` / `change-me`) and upload `TurboRush.ino.bin` from the sketch's `build` folder. You don't need a USB cable.

### Wiring (same as before)

| OLED | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO 21 |
| SDA | GPIO 22 |

## Playing

1. The OLED shows an address such as `192.168.1.57`. Open `http://192.168.1.57/` on your phone or laptop. On many devices `http://turborush.local/` also works.
2. Press **GAS** or **START** on the title screen.
3. If the ESP32 can't join your Wi-Fi within 15 seconds, it starts its own hotspot:
   **`TurboRush-ESP32`**, password **`racing123`**. Join it, then open `http://192.168.4.1/`.

Firmware updates later: `http://<IP>/ota`. **Change `OTA_PASS`** in the sketch.

## Troubleshooting

| Problem | Fix |
|---|---|
| Blank or garbled screen, or a 2-pixel line at the edge | You probably have an SSD1306. Swap the commented `U8G2_..._SSD1306...` line in `TurboRush.ino`. |
| Still blank | Try swapping `OLED_SCL` and `OLED_SDA`. Most ESP32 boards use SDA = 21, SCL = 22. |
| Choppy frame rate | Set `#define I2C_CLOCK_HZ 800000`. Most SH1106 modules handle it, and it roughly doubles the display bandwidth. |
| Controls feel laggy | Keep the phone close to the router, or use the ESP's hotspot. The status pill on the page shows the latency. |
| Page says "http" instead of "live" | The WebSocket on port 81 is blocked. The game still works, a little less smoothly. |
| "Sketch too big" | Tools → Partition Scheme → **Minimal SPIFFS (1.9MB APP with OTA)**. |
| Sound doesn't play | Tap any control once. Browsers only allow audio after a touch. Check the SOUND button. |

## Files

```
TurboRush.ino   Wi-Fi + hotspot fallback, web server, OTA, controller link, display loop
game.h          the game: track builder, physics, traffic, renderer, HUD, states
gfx.h           1-bit graphics: dithering, scaled sprites, 3x5 pixel font, screen shake
sprites.h       generated sprite art (cars, trees, signs, buildings, ...)
font.h          generated 3x5 font
ws_server.h     tiny WebSocket server (own SHA-1/Base64, no library)
web_pages.h     controller page (HTML/CSS/JS) + OTA upload page
tools/make_assets.py   ASCII-art source for every sprite + the font -> regenerates sprites.h / font.h
tools/sim/             PC simulator: runs the real game code and renders frames / a GIF
```

### Modding

- **Track:** edit `buildTrack()` in `game.h`. It is a list of `curve(...)`, `hill(...)` and `addRoad(...)` calls.
- **Art:** edit the ASCII art in `tools/make_assets.py`, then run `python3 tools/make_assets.py --preview sheet.png`.
- **Difficulty:** change `START_TIME`, the checkpoint bonus formula in `crossSegment()`, the traffic speeds in `resetCars()`, or `N_CARS`.
- **Try your changes on a PC** without flashing: `cd tools/sim && make preview` (needs g++ and Python with Pillow). It produces `preview.gif`.
