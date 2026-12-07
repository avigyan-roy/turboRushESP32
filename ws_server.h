// ws_server.h - a tiny single-client WebSocket server (RFC 6455) for the game pad.
//
// No external library: includes its own SHA-1 + Base64 for the handshake.
// Templated on the server/client classes so the very same code runs on the
// ESP32 (WiFiServer/WiFiClient) and in the PC test harness (POSIX sockets).
// A new connection replaces the old one ("last controller wins").
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

namespace wsproto {

// ------------------------------------------------------------------ SHA-1 --
static inline uint32_t rol(uint32_t v, int b) { return (v << b) | (v >> (32 - b)); }

static void sha1Block(uint32_t h[5], const uint8_t* p) {
  uint32_t w[80];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
  for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
  for (int i = 0; i < 80; i++) {
    uint32_t f, k;
    if (i < 20)      { f = (b & c) | (~b & d);           k = 0x5A827999; }
    else if (i < 40) { f = b ^ c ^ d;                    k = 0x6ED9EBA1; }
    else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
    else             { f = b ^ c ^ d;                    k = 0xCA62C1D6; }
    uint32_t t = rol(a, 5) + f + e + k + w[i];
    e = d; d = c; c = rol(b, 30); b = a; a = t;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

static void sha1(const uint8_t* data, size_t len, uint8_t out[20]) {
  uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
  uint8_t block[64];
  size_t i = 0;
  for (; i + 64 <= len; i += 64) sha1Block(h, data + i);
  size_t rem = len - i;
  memset(block, 0, 64);
  memcpy(block, data + i, rem);
  block[rem] = 0x80;
  if (rem >= 56) { sha1Block(h, block); memset(block, 0, 64); }
  uint64_t bits = (uint64_t)len * 8;
  for (int k = 0; k < 8; k++) block[63 - k] = (uint8_t)(bits >> (8 * k));
  sha1Block(h, block);
  for (int k = 0; k < 5; k++) {
    out[k * 4] = h[k] >> 24; out[k * 4 + 1] = h[k] >> 16; out[k * 4 + 2] = h[k] >> 8; out[k * 4 + 3] = h[k];
  }
}

static size_t base64(const uint8_t* in, size_t len, char* out) {
  static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t o = 0;
  for (size_t i = 0; i < len; i += 3) {
    uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < len ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < len ? in[i + 2] : 0);
    out[o++] = T[(v >> 18) & 63];
    out[o++] = T[(v >> 12) & 63];
    out[o++] = i + 1 < len ? T[(v >> 6) & 63] : '=';
    out[o++] = i + 2 < len ? T[v & 63] : '=';
  }
  out[o] = 0;
  return o;
}

// Sec-WebSocket-Accept value for a client key. out needs 29+ bytes.
static void acceptKey(const char* key, char* out) {
  static const char GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  char buf[128];
  size_t kl = strlen(key);
  if (kl > sizeof(buf) - sizeof(GUID)) kl = sizeof(buf) - sizeof(GUID);
  memcpy(buf, key, kl);
  memcpy(buf + kl, GUID, sizeof(GUID) - 1);
  uint8_t dig[20];
  sha1((const uint8_t*)buf, kl + sizeof(GUID) - 1, dig);
  base64(dig, 20, out);
}

// Case-insensitive HTTP header lookup in a raw request. Returns true if found.
static bool findHeader(const char* req, const char* name, char* out, size_t outLen) {
  size_t nl = strlen(name);
  const char* p = req;
  while ((p = strchr(p, '\n')) != nullptr) {
    p++;
    size_t i = 0;
    while (i < nl && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)name[i])) i++;
    if (i == nl && p[i] == ':') {
      const char* v = p + nl + 1;
      while (*v == ' ' || *v == '\t') v++;
      size_t o = 0;
      while (*v && *v != '\r' && *v != '\n' && o < outLen - 1) out[o++] = *v++;
      while (o && (out[o - 1] == ' ' || out[o - 1] == '\t')) o--;
      out[o] = 0;
      return true;
    }
  }
  return false;
}

// Parse one client frame from buf[0..n). Unmasks the payload in place.
// Returns bytes consumed, 0 if more data is needed, -1 on a frame we refuse.
static int parseFrame(uint8_t* buf, size_t n, uint8_t* opcode, uint8_t** payload, size_t* plen) {
  if (n < 2) return 0;
  size_t len = buf[1] & 0x7F, pos = 2;
  bool masked = buf[1] & 0x80;
  if (len == 126) {
    if (n < 4) return 0;
    len = (size_t)buf[2] << 8 | buf[3];
    pos = 4;
  } else if (len == 127) {
    return -1;                       // 64-bit lengths: far too big for a game pad
  }
  const uint8_t* mask = nullptr;
  if (masked) { if (n < pos + 4) return 0; mask = buf + pos; pos += 4; }
  if (n < pos + len) return 0;
  uint8_t* p = buf + pos;
  if (mask) for (size_t i = 0; i < len; i++) p[i] ^= mask[i & 3];
  *opcode = buf[0] & 0x0F;
  *payload = p;
  *plen = len;
  return (int)(pos + len);
}

// Build an unmasked server frame. out needs len + 4 bytes. len must be < 65536.
static size_t buildFrame(uint8_t opcode, const uint8_t* payload, size_t len, uint8_t* out) {
  size_t pos = 0;
  out[pos++] = 0x80 | (opcode & 0x0F);
  if (len < 126) out[pos++] = (uint8_t)len;
  else { out[pos++] = 126; out[pos++] = (uint8_t)(len >> 8); out[pos++] = (uint8_t)len; }
  if (len) memcpy(out + pos, payload, len);
  return pos + len;
}

}  // namespace wsproto

template <class ServerT, class ClientT>
class WsPad {
 public:
  explicit WsPad(ServerT& s) : srv(s) {}

  bool isOpen() const { return st == OPEN; }
  uint32_t connections() const { return nConn; }

  // Call every loop. onText(const char* msg, size_t len) gets each text message.
  template <class F>
  void poll(uint32_t now, F onText) {
    ClientT incoming = srv.accept();
    if (oldActive) retireStep(now);
    if (incoming) {
      if (st == OPEN) {
        // Tell the old page it was replaced (close code 4001), then let it drain
        // briefly: closing a socket with unread data sends a TCP reset and the
        // browser would never see the close code.
        if (oldActive) { drain(old); old.stop(); }
        const uint8_t bye[4] = {0x88, 0x02, 0x0F, 0xA1};
        cli.write(bye, 4);
        old = cli; oldActive = true; oldSince = now;
      } else if (st != IDLE) {
        cli.stop();
      }
      cli = incoming;
      cli.setNoDelay(true);
      st = HANDSHAKE; hsLen = 0; since = now;
    }
    if (st == HANDSHAKE) handshake(now);
    if (st != OPEN) return;
    if (!cli.connected()) { close(false); return; }
    int av;
    while (rxLen < sizeof(rx) && (av = cli.available()) > 0) {
      size_t want = sizeof(rx) - rxLen;
      if ((size_t)av < want) want = (size_t)av;
      int r = cli.read(rx + rxLen, want);
      if (r <= 0) break;
      rxLen += (size_t)r;
    }
    for (;;) {
      uint8_t op; uint8_t* pl; size_t pn;
      int used = wsproto::parseFrame(rx, rxLen, &op, &pl, &pn);
      if (used < 0 || (used == 0 && rxLen == sizeof(rx))) { close(true); return; }
      if (used == 0) break;
      lastRx = now;
      if (op == 0x1) {                                  // text
        char msg[128];
        size_t n = pn < sizeof(msg) - 1 ? pn : sizeof(msg) - 1;
        memcpy(msg, pl, n); msg[n] = 0;
        onText(msg, n);
      } else if (op == 0x8) {                           // close
        close(true); return;
      } else if (op == 0x9) {                           // ping -> pong
        send(0xA, pl, pn < 120 ? pn : 120);
      }
      memmove(rx, rx + used, rxLen - (size_t)used);
      rxLen -= (size_t)used;
    }
    if (now - lastRx > 3000) close(true);               // controller went quiet
  }

  void sendText(const char* s, size_t n) { if (st == OPEN) send(0x1, (const uint8_t*)s, n); }

 private:
  enum { IDLE, HANDSHAKE, OPEN };
  ServerT& srv;
  ClientT cli;
  uint8_t st = IDLE;
  char hs[768];
  size_t hsLen = 0;
  uint8_t rx[512];
  size_t rxLen = 0;
  uint32_t since = 0, lastRx = 0, nConn = 0;
  ClientT old;                 // replaced connection, closing gracefully
  bool oldActive = false;
  uint32_t oldSince = 0;

  static void drain(ClientT& c) {
    uint8_t junk[64];
    for (int guard = 0; guard < 32 && c.available() > 0; guard++)
      if (c.read(junk, sizeof(junk)) <= 0) break;
  }
  void retireStep(uint32_t now) {
    drain(old);
    if (!old.connected() || now - oldSince > 400) { drain(old); old.stop(); oldActive = false; }
  }

  void send(uint8_t op, const uint8_t* p, size_t n) {
    uint8_t buf[260];
    if (n > sizeof(buf) - 4) n = sizeof(buf) - 4;
    size_t len = wsproto::buildFrame(op, p, n, buf);
    cli.write(buf, len);
  }

  void close(bool sendClose) {
    if (sendClose && cli.connected()) { uint8_t b[2] = {0x88, 0x00}; cli.write(b, 2); }
    cli.stop();
    st = IDLE; rxLen = 0;
  }

  void handshake(uint32_t now) {
    while (cli.available() > 0 && hsLen < sizeof(hs) - 1) {
      int c = cli.read();
      if (c < 0) break;
      hs[hsLen++] = (char)c;
    }
    hs[hsLen] = 0;
    if (strstr(hs, "\r\n\r\n")) {
      char key[64], acc[40];
      if (!wsproto::findHeader(hs, "Sec-WebSocket-Key", key, sizeof(key))) {
        const char* bad = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
        cli.write((const uint8_t*)bad, strlen(bad));
        close(false);
        return;
      }
      wsproto::acceptKey(key, acc);
      char resp[200];
      int n = snprintf(resp, sizeof(resp),
                       "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                       "Connection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", acc);
      cli.write((const uint8_t*)resp, (size_t)n);
      st = OPEN; rxLen = 0; lastRx = now; nConn++;
    } else if (hsLen >= sizeof(hs) - 1 || now - since > 2500) {
      close(false);
    }
  }
};
