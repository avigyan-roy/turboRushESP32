// =============================================================================
//  TURBO RUSH - pseudo-3D night racer for ESP32 + 128x64 SH1106/SSD1306 OLED
//  Controlled from any phone / tablet / laptop browser over Wi-Fi.
//
//  How to play
//    1. Flash this sketch (or upload the .bin through your old /ota page).
//    2. The OLED shows an IP address. Open  http://<that IP>/  on your phone
//       or laptop (same Wi-Fi). If the ESP32 can't join your Wi-Fi it makes its
//       own hotspot "TurboRush-ESP32" (password racing123) -> http://192.168.4.1
//    3. Phone: drag the wheel area to steer, hold GAS / BRAKE, tap NITRO.
//       Laptop: arrows or WASD, Space = nitro, Enter = start / pause.
//       A USB/Bluetooth gamepad connected to the laptop works too.
//
//  Firmware updates: http://<IP>/ota  (login admin / change-me)
//
//  Files in this sketch folder (all open as tabs in the Arduino IDE):
//    TurboRush.ino  - Wi-Fi, web server, controller link, display (this file)
//    game.h         - the game: track, physics, traffic, renderer, HUD
//    gfx.h          - 1-bit drawing: dithering, scaled sprites, pixel font
//    sprites.h/font.h - generated art (edit tools/make_assets.py instead)
//    ws_server.h    - small built-in WebSocket server (no extra library)
//    web_pages.h    - the controller web page and the OTA page
//
//  Library needed: U8g2 by olikraus (Library Manager). Board: "ESP32 Dev Module".
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Wire.h>
#include <U8g2lib.h>

#include "game.h"
#include "ws_server.h"
#include "web_pages.h"

// ------------------------------------------------------------- settings -----
const char* WIFI_SSID = "PRANAB_EXT";
const char* WIFI_PASS = "Ppppp111";
const char* HOSTNAME  = "turborush";          // also http://turborush.local/
const char* AP_SSID   = "TurboRush-ESP32";    // fallback hotspot if Wi-Fi fails
const char* AP_PASS   = "racing123";          // min. 8 characters
const char* OTA_USER  = "admin";
const char* OTA_PASS  = "change-me";

#define OLED_SCL 21
#define OLED_SDA 22
// 400 kHz is safe. Many SH1106 boards also run at 800000 -> noticeably smoother.
#define I2C_CLOCK_HZ 400000

// Your display. If the picture is shifted by 2 pixels or garbled, you probably
// have an SSD1306: swap the comment on the next two lines.
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);
// U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

// ------------------------------------------------------------- globals ------
WebServer server(80);
WiFiServer wsServer(81);
WsPad<WiFiServer, WiFiClient> pad(wsServer);
Preferences prefs;

struct PadState {
  float steer = 0, gas = 0;
  bool brake = false, nitro = false;
  int clientId = -1;
  int startSeq = 0;
  uint32_t lastMs = 0;
} padState;

static volatile bool startPending = false;
static uint16_t pendingEvents = 0;     // game events not yet sent to the browser
static bool otaAuthed = false;
static bool apMode = false;
static uint32_t lastFrameMs = 0, lastTelemetryMs = 0;

// ------------------------------------------------------------- display ------
static void showText(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr, const char* l4 = nullptr) {
  gfx::fb = u8g2.getBufferPtr();
  gfx::clear();
  gfx::textCentered(2, "TURBO RUSH", 2, false);
  gfx::hspan(0, 127, 14, 16);
  if (l1) gfx::textCentered(20, l1, 1, false);
  if (l2) gfx::textCentered(30, l2, 1, false);
  if (l3) gfx::textCentered(40, l3, 1, false);
  if (l4) gfx::textCentered(50, l4, 1, false);
  u8g2.sendBuffer();
}

// --------------------------------------------------------- controller -------
// Message from the browser: "c,<id>,<steer -100..100>,<gas 0..100>,<brake>,<nitro>,<startSeq>"
// Ping: "p,<n>"  -> we answer "q,<n>"
static void handlePadMessage(const char* m, bool viaWs) {
  if (m[0] == 'p' && m[1] == ',') {
    if (viaWs) { char r[24]; int n = snprintf(r, sizeof(r), "q,%s", m + 2); pad.sendText(r, n); }
    return;
  }
  int id, st, gs, br, ni, sq;
  if (sscanf(m, "c,%d,%d,%d,%d,%d,%d", &id, &st, &gs, &br, &ni, &sq) != 6) return;
  padState.steer = constrain(st, -100, 100) / 100.0f;
  padState.gas = constrain(gs, 0, 100) / 100.0f;
  padState.brake = br != 0;
  padState.nitro = ni != 0;
  if (id != padState.clientId) {            // new controller: sync, don't fire
    padState.clientId = id;
    padState.startSeq = sq;
  } else if (sq != padState.startSeq) {
    padState.startSeq = sq;
    startPending = true;
  }
  padState.lastMs = millis();
}

static int buildTelemetry(char* buf, int size) {
  int n = game::telemetry(buf, size);
  if (pendingEvents && n < size - 10) {
    n += snprintf(buf + n, size - n, ";e,%u", (unsigned)pendingEvents);
    pendingEvents = 0;
  }
  return n;
}

// ------------------------------------------------------------- web ----------
static void setupWeb() {
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html", PAD_HTML);
  });

  // HTTP fallback for browsers/networks where the WebSocket can't connect
  server.on("/c", HTTP_GET, []() {
    char buf[128];
    if (pad.isOpen()) {                       // another device is driving over WebSocket
      int n = game::telemetry(buf, sizeof(buf) - 3);
      snprintf(buf + n, sizeof(buf) - n, ";b");
    } else {
      if (server.hasArg("m")) handlePadMessage(server.arg("m").c_str(), false);
      buildTelemetry(buf, sizeof(buf));
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", buf);
  });

  server.on("/ota", HTTP_GET, []() {
    if (!server.authenticate(OTA_USER, OTA_PASS)) return server.requestAuthentication();
    server.send_P(200, "text/html", OTA_HTML);
  });

  server.on("/update", HTTP_POST,
    []() {
      if (!otaAuthed) return server.requestAuthentication();
      bool ok = !Update.hasError();
      server.sendHeader("Connection", "close");
      server.send(200, "text/plain", ok ? "Update OK. Rebooting..." : "Update FAILED. Check the file and try again.");
      if (ok) {
        showText("UPDATE OK", "REBOOTING...");
        delay(800);
        ESP.restart();
      } else {
        showText("UPDATE FAILED");
      }
    },
    []() {
      HTTPUpload& up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        otaAuthed = server.authenticate(OTA_USER, OTA_PASS);
        if (!otaAuthed) return;
        showText("FIRMWARE UPDATE", "RECEIVING...");
        Update.begin(UPDATE_SIZE_UNKNOWN);
      } else if (!otaAuthed) {
        return;
      } else if (up.status == UPLOAD_FILE_WRITE) {
        Update.write(up.buf, up.currentSize);
        static uint32_t lastDraw = 0;
        if (millis() - lastDraw > 400) {
          lastDraw = millis();
          char kb[24];
          snprintf(kb, sizeof(kb), "%u KB", (unsigned)(up.totalSize / 1024));
          showText("FIRMWARE UPDATE", "RECEIVING...", kb, "DO NOT POWER OFF");
        }
      } else if (up.status == UPLOAD_FILE_END) {
        Update.end(true);
      } else if (up.status == UPLOAD_FILE_ABORTED) {
        if (Update.isRunning()) Update.abort();
      }
    });

  server.onNotFound([]() {
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });

  server.begin();
  wsServer.begin();
  wsServer.setNoDelay(true);
}

// ------------------------------------------------------------- wifi ---------
static void setupWifi() {
  showText("CONNECTING TO WIFI", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  int dots = 0;
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(250);
    char d[12] = "";
    for (int i = 0; i < (dots % 6); i++) strcat(d, ".");
    dots++;
    showText("CONNECTING TO WIFI", WIFI_SSID, d);
  }
  char ipLine[40];
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);                       // much lower controller latency
    String ip = WiFi.localIP().toString();
    Serial.printf("Wi-Fi OK. Open http://%s/\n", ip.c_str());
    snprintf(ipLine, sizeof(ipLine), "%s", ip.c_str());
    game::setInfo(ipLine);
    showText("OPEN IN YOUR BROWSER:", ipLine, "OR TURBORUSH.LOCAL", "(SAME WIFI)");
  } else {
    apMode = true;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    WiFi.setSleep(false);
    String ip = WiFi.softAPIP().toString();
    Serial.printf("Wi-Fi failed. Hotspot %s / %s -> http://%s/\n", AP_SSID, AP_PASS, ip.c_str());
    snprintf(ipLine, sizeof(ipLine), "%s", ip.c_str());
    game::setInfo(ipLine);
    showText("JOIN WIFI: TURBORUSH-ESP32", "PASSWORD: RACING123", "THEN OPEN", ip.c_str());
  }
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  delay(3500);
}

// ------------------------------------------------------------- main ---------
void setup() {
  Serial.begin(115200);
  u8g2.setBusClock(I2C_CLOCK_HZ);
  u8g2.begin();

  prefs.begin("turborush", false);
  game::setBest(prefs.getUInt("best", 0));
  game::onNewBest = [](uint32_t b) { prefs.putUInt("best", b); };

  showText("STARTING...");
  game::init();
  setupWifi();
  setupWeb();
  lastFrameMs = millis();
}

void loop() {
  server.handleClient();
  pad.poll(millis(), [](const char* msg, size_t) { handlePadMessage(msg, true); });

  const uint32_t now = millis();
  float dt = (now - lastFrameMs) / 1000.0f;
  lastFrameMs = now;

  game::Input in;
  const uint32_t age = now - padState.lastMs;
  const bool fresh = padState.lastMs != 0 && age < 600;      // input still valid
  in.connected = padState.lastMs != 0 && age < 1500;          // pause if pad vanishes
  in.steer = fresh ? padState.steer : 0;
  in.gas = fresh ? padState.gas : 0;
  in.brake = fresh && padState.brake;
  in.nitro = fresh && padState.nitro;
  in.startPressed = startPending;
  startPending = false;

  game::update(dt, in);
  pendingEvents |= game::takeEvents();

  // stream telemetry (speed, time, score, events) to the browser ~10x/second
  if (pad.isOpen() && (pendingEvents || now - lastTelemetryMs >= 100)) {
    lastTelemetryMs = now;
    char buf[128];
    int n = buildTelemetry(buf, sizeof(buf));
    pad.sendText(buf, n);
  }

  gfx::fb = u8g2.getBufferPtr();
  game::render();
  u8g2.sendBuffer();
}
