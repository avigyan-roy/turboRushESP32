#!/usr/bin/env python3
"""
Turbo Rush asset builder.

All the game's graphics are drawn here as ASCII art, then compiled into
../sprites.h (sprites) and ../font.h (3x5 pixel font).

Sprite characters:
  ' '  transparent        '#'  white pixel        '.'  black pixel (opaque)
  ':'  50% dither          '+'  25% dither          'L'  lamp (white when lit)
  'T'  tyre tread (animated stripes)

Run:  python3 tools/make_assets.py            -> regenerates headers
      python3 tools/make_assets.py --preview  -> also writes a PNG sprite sheet
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def mirror(rows, center=False):
    """Build a symmetric sprite from its left half."""
    out = []
    for r in rows:
        right = r[::-1]
        if center:
            right = right[1:]
        out.append(r + right.translate(str.maketrans("<>/\\", "><\\/")))
    return out


# ----------------------------------------------------------------------------
# Sprites.  unit = world units per art pixel (bigger = drawn larger in the world)
# ----------------------------------------------------------------------------
SPRITES = {}


def sprite(name, rows, unit, solid=True, mirror_half=False, center=False):
    if mirror_half:
        rows = mirror(rows, center)
    w = max(len(r) for r in rows)
    rows = [r.ljust(w) for r in rows]
    SPRITES[name] = dict(rows=rows, w=w, h=len(rows), unit=unit, solid=solid)


# Player car / traffic sports car, rear view (32 x 17)
sprite("CAR_SPORT", [
    "          ######",
    "        ##......",
    "       #........",
    "      #.........",
    "     #..........",
    "  ##############",
    " #::::::::::::::",
    "################",
    "#LLLL#::::::::::",
    "#LLLL#::::::####",
    "######::::::#...",
    "#:::::::::::####",
    "################",
    " .TTTT..........",
    " .TTTT.  ##   ..",
    " .TTTT.         ",
    "  ....          ",
], unit=28, mirror_half=True)

# Boxy hatchback (28 x 18)
sprite("CAR_HATCH", [
    "      ########",
    "     #.......",
    "    #........",
    "    #........",
    "    #........",
    "   ###########",
    "  #:::::::::::",
    "  #LL#::::::##",
    "  #LL#::::::#.",
    "  #::::::::::#",
    "  ############",
    "  ............",
    "  .TTT........",
    "  .TTT.       ",
    "  .TTT.       ",
    "   ...        ",
], unit=28, mirror_half=True)

# Delivery van (30 x 26)
sprite("CAR_VAN", [
    "  #############",
    " #::::::::::::#",
    " #:###########.",
    " #:#.........#.",
    " #:#.........#.",
    " #:#.........#.",
    " #:###########.",
    " #::::::::::::#",
    " #::::::::::::#",
    " #::::::::::::#",
    " #::::::::::::#",
    " #::::::::::::#",
    " #LL::::::::::#",
    " #LL::::::::::#",
    " #::::::::::::#",
    " #::::::::::::#",
    " ##############",
    " #.....######..",
    " ##############",
    " .TTT..........",
    " .TTT.         ",
    " .TTT.         ",
    "  ...          ",
], unit=28, mirror_half=True)

# Big truck trailer (36 x 34)
sprite("CAR_TRUCK", [
    "##################",
    "#::::::::::::::::#",
    "#:##############:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:#++++++++++++#:#",
    "#:##############:#",
    "#::::::::::::::::#",
    "##################",
    "#LL.............##",
    "#LL..............#",
    "##################",
    " ................ ",
    " .TTTT.TTTT...... ",
    " .TTTT.TTTT.      ",
    " .TTTT.TTTT.      ",
    "  ....  ...       ",
], unit=28, mirror_half=True)

# Pine tree (22 x 40)
sprite("PINE", [
    "          #",
    "         #:",
    "        #::",
    "       #:::",
    "      #::::",
    "     #:::::",
    "    ###::::",
    "      #::::",
    "     #:::::",
    "    #::::::",
    "   #:::::::",
    "  ####:::::",
    "     #:::::",
    "    #::::::",
    "   #:::::::",
    "  #::::::::",
    " #:::::::::",
    "####:::::::",
    "   #:::::::",
    "  #::::::::",
    " #:::::::::",
    "#::::::::::",
    "###########",
    "        #..",
    "        #..",
    "        #..",
    "        #..",
    "        ###",
], unit=95, mirror_half=True, center=True)

# Palm tree (26 x 40)
sprite("PALM", [
    "      ####          ####  ",
    "    ##::::##      ##::::# ",
    "   #:::##:::#   ##:::##::#",
    "  #::#    ##:# #::##    #:",
    "  #:#       #:#:#        #",
    " #:#     ####:###:###     ",
    " ##    ##::::#.#::::##    ",
    " #    #::###:#.#:###::#   ",
    "     #::#   #.#.#   #::#  ",
    "     #:#    #...#    #:#  ",
    "     ##      #..#     ##  ",
    "     #       #..#      #  ",
    "              #.#         ",
    "              #..#        ",
    "              #..#        ",
    "               #..#       ",
    "               #..#       ",
    "               #..#       ",
    "               #..#       ",
    "              #..#        ",
    "              #..#        ",
    "              #..#        ",
    "             #..#         ",
    "             #..#         ",
    "             #..#         ",
    "             #..#         ",
    "            #...#         ",
    "           #.....#        ",
    "          #########       ",
], unit=95)

# Bush (16 x 9)
sprite("BUSH", [
    "     ###",
    "   ##:::",
    "  #:::::",
    " #::::::",
    " #::::::",
    "#:::::::",
    "#:::::::",
    "########",
], unit=70, solid=False, mirror_half=True)

# Rock / boulder (18 x 11)
sprite("ROCK", [
    "      #####       ",
    "    ##:::::##     ",
    "   #::::::::::##  ",
    "  #:::::+++::::::#",
    " #::::+++++++::::#",
    " #:::++++++++++::#",
    "#:::+++++++++++::#",
    "#::+++++++++++++:#",
    "#:+++++++++++++++#",
    "##################",
], unit=80)

# Street lamp, left side of road; arm points right (towards the road) (14 x 44)
sprite("LAMP", [
    "  #######     ",
    " #:::::::#####",
    " #:#     #####",
    " #:#     #LLL#",
    " #:#      ### ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    " #:#          ",
    "#:::#         ",
    "#####         ",
], unit=110)

# Curve warning sign: chevrons pointing right (18 x 18)
sprite("SIGN_R", [
    "##################",
    "#................#",
    "#.##.....##......#",
    "#..##.....##.....#",
    "#...##.....##....#",
    "#....##.....##...#",
    "#.....##.....##..#",
    "#....##.....##...#",
    "#...##.....##....#",
    "#..##.....##.....#",
    "#.##.....##......#",
    "#................#",
    "##################",
    "   #.#      #.#   ",
    "   #.#      #.#   ",
    "   #.#      #.#   ",
    "   #.#      #.#   ",
    "   ###      ###   ",
], unit=70)

# Billboard and city tower are generated (text comes from the 3x5 font below)
def _text_rows(text, fg='.', bg='#'):
    rows = ["", "", "", "", ""]
    for i, ch in enumerate(text):
        g = FONT[ch].split()
        for y in range(5):
            rows[y] += (bg if i else "") + "".join(fg if c == '#' else bg for c in g[y])
    return rows


def _billboard(line1, line2):
    t1, t2 = _text_rows(line1), _text_rows(line2)
    w = max(len(t1[0]), len(t2[0])) + 6
    rows = ["#" * w, "#" + "." * (w - 2) + "#", "#." + "#" * (w - 4) + ".#"]
    for r in t1:
        rows.append("#.#" + r.center(w - 6, '#') + "#.#")
    rows.append("#." + "#" * (w - 4) + ".#")
    rows.append("#." + ":" * (w - 4) + ".#")
    rows.append("#." + "#" * (w - 4) + ".#")
    for r in t2:
        rows.append("#.#" + r.center(w - 6, '#') + "#.#")
    rows.append("#." + "#" * (w - 4) + ".#")
    rows.append("#" + "." * (w - 2) + "#")
    rows.append("#" * w)
    post = " " * 5 + "#.#" + " " * (w - 16) + "#.#" + " " * 5
    rows += [post] * 9 + [" " * 5 + "###" + " " * (w - 16) + "###" + " " * 5]
    return rows


def _tower(w=24, floors=13, seed=7):
    import random
    rnd = random.Random(seed)
    rows = [" " * 3 + "#" * (w - 6) + " " * 3, " " * 3 + "#" + "." * (w - 8) + "#" + " " * 3, "#" * w]
    for f in range(floors):
        row = "#."
        while len(row) < w - 3:
            row += rnd.choice("#L......+") * 2 + "."
        row = row[:w - 1].ljust(w - 1, '.') + "#"
        rows += ["#" + "." * (w - 2) + "#", row, row]
    rows += ["#" + "." * (w - 2) + "#",
             "#" + "." * (w // 2 - 4) + "######" + "." * (w - w // 2 - 4) + "#",
             "#" + "." * (w // 2 - 4) + "#....#" + "." * (w - w // 2 - 4) + "#",
             "#" * w]
    return rows


# Nitro canister pickup (12 x 14)
sprite("NITRO", [
    "    ####    ",
    "   #....#   ",
    "  ########  ",
    "  #......#  ",
    "  #.#..#.#  ",
    "  #.##.#.#  ",
    "  #.#.##.#  ",
    "  #.#..#.#  ",
    "  #......#  ",
    "  #::::::#  ",
    "  #......#  ",
    "  #::::::#  ",
    "  ########  ",
], unit=40, solid=False)

# Cactus (14 x 28) for the canyon
sprite("CACTUS", [
    "     ###      ",
    "    #:::#     ",
    "    #:::#     ",
    "    #:::#  ## ",
    " ## #:::# #::#",
    "#::##:::# #::#",
    "#::##:::# #::#",
    "#::##:::###::#",
    "#::##:::::::# ",
    "#:::::::::##  ",
    " ##:::::##    ",
    "   #:::#      ",
    "    #:::#     ",
    "    #:::#     ",
    "    #:::#     ",
    "    #:::#     ",
    "    #:::#     ",
    "    #:::#     ",
    "    #####     ",
], unit=95)

# ----------------------------------------------------------------------------
# 3x5 font
# ----------------------------------------------------------------------------
FONT = {
    ' ': "... ... ... ... ...",
    '0': "### #.# #.# #.# ###",
    '1': ".#. ##. .#. .#. ###",
    '2': "### ..# ### #.. ###",
    '3': "### ..# .## ..# ###",
    '4': "#.# #.# ### ..# ..#",
    '5': "### #.. ### ..# ###",
    '6': "### #.. ### #.# ###",
    '7': "### ..# ..# .#. .#.",
    '8': "### #.# ### #.# ###",
    '9': "### #.# ### ..# ###",
    'A': ".#. #.# ### #.# #.#",
    'B': "##. #.# ##. #.# ##.",
    'C': ".## #.. #.. #.. .##",
    'D': "##. #.# #.# #.# ##.",
    'E': "### #.. ##. #.. ###",
    'F': "### #.. ##. #.. #..",
    'G': ".## #.. #.# #.# .##",
    'H': "#.# #.# ### #.# #.#",
    'I': "### .#. .#. .#. ###",
    'J': "..# ..# ..# #.# .#.",
    'K': "#.# #.# ##. #.# #.#",
    'L': "#.. #.. #.. #.. ###",
    'M': "#.# ### ### #.# #.#",
    'N': "##. #.# #.# #.# #.#",
    'O': ".#. #.# #.# #.# .#.",
    'P': "##. #.# ##. #.. #..",
    'Q': ".#. #.# #.# ##. .##",
    'R': "##. #.# ##. #.# #.#",
    'S': ".## #.. .#. ..# ##.",
    'T': "### .#. .#. .#. .#.",
    'U': "#.# #.# #.# #.# ###",
    'V': "#.# #.# #.# #.# .#.",
    'W': "#.# #.# ### ### #.#",
    'X': "#.# #.# .#. #.# #.#",
    'Y': "#.# #.# .#. .#. .#.",
    'Z': "### ..# .#. #.. ###",
    ':': "... .#. ... .#. ...",
    '.': "... ... ... ... .#.",
    ',': "... ... ... .#. #..",
    '!': ".#. .#. .#. ... .#.",
    '?': "##. ..# .#. ... .#.",
    '+': "... .#. ### .#. ...",
    '-': "... ... ### ... ...",
    '/': "..# ..# .#. #.. #..",
    '%': "#.# ..# .#. #.. #.#",
    "'": ".#. .#. ... ... ...",
    '<': "..# .#. #.. .#. ..#",
    '>': "#.. .#. ..# .#. #..",
    '(': ".#. #.. #.. #.. .#.",
    ')': ".#. ..# ..# ..# .#.",
    '=': "... ### ... ### ...",
    '*': "... #.# .#. #.# ...",
    '_': "... ... ... ... ###",
    '#': "#.# ### #.# ### #.#",
    '@': "### #.# ### #.. ###",
}


sprite("BILLBOARD", _billboard("TURBO RUSH", "ESP32 GP"), unit=110)
sprite("TOWER", _tower(), unit=170)


def font_header():
    lines = ["// Generated by tools/make_assets.py - 3x5 pixel font, ASCII 32..95",
             "#pragma once", "#include <stdint.h>", "",
             "// 15 bits per glyph, row-major, bit 14 = top-left pixel",
             "static const uint16_t FONT3X5[64] = {"]
    for code in range(32, 96):
        ch = chr(code)
        g = FONT.get(ch, FONT['?'] if ch not in FONT else FONT[ch])
        bits = 0
        rows = g.split()
        assert len(rows) == 5 and all(len(r) == 3 for r in rows), ch
        for r in rows:
            for c in r:
                bits = (bits << 1) | (1 if c == '#' else 0)
        esc = ch.replace('\\', '\\\\')
        lines.append("  0x%04X, // '%s'" % (bits, esc))
    lines.append("};")
    return "\n".join(lines) + "\n"


def sprites_header():
    out = ["// Generated by tools/make_assets.py - edit the ASCII art there, not here.",
           "#pragma once", "#include <stdint.h>", "",
           "// ' ' clear  '#' white  '.' black  ':' 50% dither  '+' 25% dither",
           "// 'L' light (white when lit)  'T' animated tyre tread",
           "struct Sprite {",
           "  uint8_t w, h;",
           "  float unit;      // world units per art pixel",
           "  uint8_t solid;   // 1 = crashing into it stops the car",
           "  const char* px;  // w*h chars, row-major",
           "};", ""]
    names = []
    for name, s in SPRITES.items():
        out.append("static const char SPR_%s_PX[] =" % name)
        for r in s['rows']:
            assert len(r) == s['w']
            out.append('  "%s"' % r.replace('\\', '\\\\'))
        out[-1] += ";"
        names.append(name)
    out.append("")
    out.append("enum SpriteId : uint8_t {")
    out.append("  SPR_NONE = 0,")
    for n in names:
        out.append("  SPR_%s," % n)
    out.append("  SPR_COUNT")
    out.append("};")
    out.append("")
    out.append("static const Sprite SPRITES[SPR_COUNT] = {")
    out.append("  {0, 0, 0.0f, 0, \"\"},")
    for n in names:
        s = SPRITES[n]
        out.append("  {%d, %d, %.1ff, %d, SPR_%s_PX}," % (s['w'], s['h'], s['unit'], 1 if s['solid'] else 0, n))
    out.append("};")
    return "\n".join(out) + "\n"


def preview(path):
    from PIL import Image, ImageDraw
    S = 4
    pad = 6
    total_w = sum(s['w'] for s in SPRITES.values()) + pad * (len(SPRITES) + 1)
    max_h = max(s['h'] for s in SPRITES.values())
    img = Image.new("RGB", (total_w * S, (max_h + pad * 2) * S + 60 * S // 2), (40, 40, 60))
    px = img.load()
    x0 = pad
    for name, s in SPRITES.items():
        for y, row in enumerate(s['rows']):
            for x, c in enumerate(row):
                gx, gy = x0 + x, pad + y
                col = None
                if c == '#' or c == 'L' or (c == 'T' and y % 2 == 0):
                    col = (230, 240, 255)
                elif c == '.' or c == 'T':
                    col = (0, 0, 0)
                elif c == ':':
                    col = (230, 240, 255) if (gx + gy) % 2 == 0 else (0, 0, 0)
                elif c == '+':
                    col = (230, 240, 255) if (gx % 2 == 0 and gy % 2 == 0) else (0, 0, 0)
                if col:
                    for dy in range(S):
                        for dx in range(S):
                            px[gx * S + dx, gy * S + dy] = col
        x0 += s['w'] + pad
    # font
    text = "".join(chr(c) for c in range(32, 96))
    fx, fy = pad, (max_h + pad * 2)
    for i, ch in enumerate(text):
        rows = FONT.get(ch, FONT['?']).split()
        for y, r in enumerate(rows):
            for x, c in enumerate(r):
                if c == '#':
                    gx, gy = fx + i * 4 + x, fy + y
                    for dy in range(S):
                        for dx in range(S):
                            px[gx * S + dx, gy * S + dy] = (255, 220, 80)
    img.save(path)
    print("preview ->", path)


if __name__ == "__main__":
    with open(os.path.join(ROOT, "font.h"), "w") as f:
        f.write(font_header())
    with open(os.path.join(ROOT, "sprites.h"), "w") as f:
        f.write(sprites_header())
    print("wrote font.h and sprites.h (%d sprites)" % len(SPRITES))
    if "--preview" in sys.argv:
        i = sys.argv.index("--preview")
        out = sys.argv[i + 1] if len(sys.argv) > i + 1 else os.path.join(ROOT, "sprites_preview.png")
        preview(out)
