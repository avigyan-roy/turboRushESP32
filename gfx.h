// gfx.h - tiny 1-bit graphics library for a 128x64 page-format framebuffer.
//
// The buffer layout matches U8g2's full-frame buffer for SH1106/SSD1306:
//   8 pages of 128 bytes; byte (page*128 + x), bit (y & 7) = pixel (x, y).
// So on the ESP32 we simply point gfx::fb at u8g2.getBufferPtr().
// No Arduino dependencies, so the same code also runs in the PC simulator.
#pragma once
#include <stdint.h>
#include <string.h>
#include "font.h"
#include "sprites.h"

#define SCR_W 128
#define SCR_H 64

namespace gfx {

static uint8_t* fb = nullptr;      // 1024-byte frame buffer
static uint8_t lightsOn = 0;       // sprite 'L' pixels lit?
static uint8_t treadPhase = 0;     // sprite 'T' pixel animation phase

// 4x4 ordered-dither threshold matrix
static const uint8_t BAYER[4][4] = {
  { 0,  8,  2, 10},
  {12,  4, 14,  6},
  { 3, 11,  1,  9},
  {15,  7, 13,  5}};

static inline bool dith(int x, int y, int level) {   // level 0..16
  return BAYER[y & 3][x & 3] < level;
}

static inline void clear() { memset(fb, 0, SCR_W * SCR_H / 8); }

static inline void pset(int x, int y) {
  if ((unsigned)x < SCR_W && (unsigned)y < SCR_H) fb[(y >> 3) * SCR_W + x] |= (1 << (y & 7));
}
static inline void pclr(int x, int y) {
  if ((unsigned)x < SCR_W && (unsigned)y < SCR_H) fb[(y >> 3) * SCR_W + x] &= ~(1 << (y & 7));
}
static inline void pput(int x, int y, bool on) { if (on) pset(x, y); else pclr(x, y); }
static inline void pxor(int x, int y) {
  if ((unsigned)x < SCR_W && (unsigned)y < SCR_H) fb[(y >> 3) * SCR_W + x] ^= (1 << (y & 7));
}
static inline bool pget(int x, int y) {
  if ((unsigned)x < SCR_W && (unsigned)y < SCR_H) return fb[(y >> 3) * SCR_W + x] & (1 << (y & 7));
  return false;
}

// Horizontal span with a dither level: 16 = solid white, 0 = solid black.
static void hspan(int x0, int x1, int y, int level) {
  if ((unsigned)y >= SCR_H) return;
  if (x0 < 0) x0 = 0;
  if (x1 > SCR_W - 1) x1 = SCR_W - 1;
  if (x0 > x1) return;
  uint8_t* p = fb + (y >> 3) * SCR_W;
  const uint8_t bit = 1 << (y & 7);
  if (level >= 16) { for (int x = x0; x <= x1; x++) p[x] |= bit; return; }
  if (level <= 0) { for (int x = x0; x <= x1; x++) p[x] &= ~bit; return; }
  const uint8_t* row = BAYER[y & 3];
  for (int x = x0; x <= x1; x++) {
    if (row[x & 3] < level) p[x] |= bit; else p[x] &= ~bit;
  }
}

static void vline(int x, int y0, int y1, bool on = true) {
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  for (int y = y0; y <= y1; y++) pput(x, y, on);
}

static void fillRect(int x, int y, int w, int h, int level = 16) {
  for (int yy = y; yy < y + h; yy++) hspan(x, x + w - 1, yy, level);
}

static void rect(int x, int y, int w, int h) {
  hspan(x, x + w - 1, y, 16);
  hspan(x, x + w - 1, y + h - 1, 16);
  vline(x, y, y + h - 1);
  vline(x + w - 1, y, y + h - 1);
}

static void line(int x0, int y0, int x1, int y1, bool on = true) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
  int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (int guard = 0; guard < 512; guard++) {
    pput(x0, y0, on);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

static void disc(int cx, int cy, int r, int level = 16) {
  for (int dy = -r; dy <= r; dy++) {
    int w = 0;
    while ((w + 1) * (w + 1) + dy * dy <= r * r + r) w++;
    hspan(cx - w, cx + w, cy + dy, level);
  }
}

// Invert the whole screen (used for impact flashes)
static void invert() { for (int i = 0; i < SCR_W * SCR_H / 8; i++) fb[i] ^= 0xFF; }

// Shift the whole frame by (dx, dy) pixels for screen shake. Vacated area is black.
static void shift(int dx, int dy) {
  if (dx) {
    for (int page = 0; page < 8; page++) {
      uint8_t* p = fb + page * SCR_W;
      if (dx > 0) { memmove(p + dx, p, SCR_W - dx); memset(p, 0, dx); }
      else        { memmove(p, p - dx, SCR_W + dx); memset(p + SCR_W + dx, 0, -dx); }
    }
  }
  if (dy) {
    for (int x = 0; x < SCR_W; x++) {
      uint64_t col = 0;
      for (int page = 0; page < 8; page++) col |= (uint64_t)fb[page * SCR_W + x] << (page * 8);
      col = dy > 0 ? (col << dy) : (col >> -dy);
      for (int page = 0; page < 8; page++) fb[page * SCR_W + x] = (uint8_t)(col >> (page * 8));
    }
  }
}

// ---------------------------------------------------------------- sprites --
static inline void spritePixel(char c, int x, int y) {
  switch (c) {
    case '#': pset(x, y); break;
    case '.': pclr(x, y); break;
    case ':': pput(x, y, ((x + y) & 1) == 0); break;
    case '+': pput(x, y, (x & 1) == 0 && (y & 1) == 0); break;
    case 'L': pput(x, y, lightsOn); break;
    case 'T': pput(x, y, ((y + treadPhase) & 1) == 0); break;
    default: break;   // transparent
  }
}

// Draw sprite at 1:1 with top-left (x,y). skew shears rows sideways (for leaning).
static void blit(const Sprite& s, int x, int y, float skew = 0.0f) {
  for (int sy = 0; sy < s.h; sy++) {
    int off = (int)(skew * (float)(s.h - 1 - sy) / (float)s.h + (skew >= 0 ? 0.5f : -0.5f));
    const char* row = s.px + sy * s.w;
    for (int sx = 0; sx < s.w; sx++) spritePixel(row[sx], x + sx + off, y + sy);
  }
}

// Draw sprite scaled into the box (dx,dy,dw,dh); rows at y >= clipY are hidden.
static void blitScaled(const Sprite& s, int dx, int dy, int dw, int dh, int clipY = SCR_H, bool flip = false) {
  if (dw <= 0 || dh <= 0) return;
  if (clipY > SCR_H) clipY = SCR_H;
  int y0 = dy < 0 ? 0 : dy;
  int y1 = dy + dh < clipY ? dy + dh : clipY;
  int x0 = dx < 0 ? 0 : dx;
  int x1 = dx + dw < SCR_W ? dx + dw : SCR_W;
  if (x0 >= x1 || y0 >= y1) return;
  // 16.16 fixed point stepping through the source art
  const int32_t stepX = ((int32_t)s.w << 16) / dw;
  const int32_t stepY = ((int32_t)s.h << 16) / dh;
  for (int y = y0; y < y1; y++) {
    int sy = (int)(((int64_t)(y - dy) * stepY) >> 16);
    if (sy >= s.h) sy = s.h - 1;
    const char* row = s.px + sy * s.w;
    int32_t fx = (x0 - dx) * stepX;
    for (int x = x0; x < x1; x++, fx += stepX) {
      int sx = fx >> 16;
      if (sx >= s.w) sx = s.w - 1;
      spritePixel(row[flip ? (s.w - 1 - sx) : sx], x, y);
    }
  }
}

// ------------------------------------------------------------------- text --
static inline uint16_t glyph(char c) {
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c < 32 || c > 95) c = '?';
  return FONT3X5[c - 32];
}

static int textWidth(const char* s, int scale = 1) {
  int n = (int)strlen(s);
  return n ? (n * 4 - 1) * scale : 0;
}

// color: 1 = white, 0 = black
static void text(int x, int y, const char* s, int scale = 1, bool color = true) {
  for (; *s; s++, x += 4 * scale) {
    uint16_t g = glyph(*s);
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < 3; c++)
        if (g & (1 << (14 - (r * 3 + c))))
          for (int a = 0; a < scale; a++)
            for (int b = 0; b < scale; b++) pput(x + c * scale + b, y + r * scale + a, color);
  }
}

// White text with a 1px black outline so it reads over any background.
static void textOutlined(int x, int y, const char* s, int scale = 1) {
  for (int oy = -1; oy <= 1; oy++)
    for (int ox = -1; ox <= 1; ox++)
      if (ox || oy) text(x + ox, y + oy, s, scale, false);
  text(x, y, s, scale, true);
}

static void textCentered(int y, const char* s, int scale = 1, bool outline = true) {
  int x = (SCR_W - textWidth(s, scale)) / 2;
  if (outline) textOutlined(x, y, s, scale); else text(x, y, s, scale);
}

static void textRight(int xr, int y, const char* s, int scale = 1, bool outline = true) {
  int x = xr - textWidth(s, scale) + 1;
  if (outline) textOutlined(x, y, s, scale); else text(x, y, s, scale);
}

}  // namespace gfx
