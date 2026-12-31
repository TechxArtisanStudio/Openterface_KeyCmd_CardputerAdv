#!/usr/bin/env python3
"""M5Burner cover generator for KeyCmd.

Outputs (next to this script):
  cover-16x9.png  1600x900   primary cover (burner.m5stack.com cards are 16:9)
  cover-4x3.png   1440x1080  fallback for 4:3 lists / older M5Burner layouts

Sources: real KeyCmd UI screenshots in docs/keycmd-manual/shots and the
Cardputer-Adv Blender render blender/cardputer_adv/out/render_detail.png.

Layout notes for burner.m5stack.com (2026 web UI, checked in its JS bundle):
  * cards render the cover 16:9 with object-cover, a `v<version>` badge at
    the top-left and a dark bottom gradient; the detail view overlays the
    category + firmware title in white at the bottom-left.
  * keep the top-left corner and the bottom-left band free of important
    content so those overlays stay readable.

Run:  python3 docs/m5burner/make_cover.py
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "keycmd-manual" / "shots"
RENDER = ROOT / "blender" / "cardputer_adv" / "out" / "render_detail.png"
OUT = Path(__file__).resolve().parent

AV = "/System/Library/Fonts/Avenir Next.ttc"  # 0 bold, 2 demi, 5 medium, 7 regular
MONO = "/System/Library/Fonts/Menlo.ttc"      # has the U+2192 arrow glyph
S = 2  # supersampling factor

BG_TOP = (9, 16, 32)
BG_BOT = (13, 24, 47)
WHITE = (248, 250, 252)
TEXT2 = (203, 214, 232)
MUTED = (140, 158, 187)
ORANGE = (249, 115, 22)
CHIP_BG = (17, 31, 58)
CHIP_LINE = (42, 62, 100)
CHIP_TXT = (226, 236, 250)
CARD_LINE = (52, 74, 114)
DOTS = [(96, 165, 250), (34, 211, 238), (52, 211, 153), (167, 139, 250), (251, 191, 36), (251, 113, 133)]

CHIPS = [
    ("BLE HID passthrough", DOTS[0]),
    ("SSH terminal + profiles", DOTS[2]),
    ("WiFi phone keyboard", DOTS[4]),
    ("Macros (built-in + SD)", DOTS[1]),
    ("AI Agent planner", DOTS[3]),
    ("USB-host keyboard build", DOTS[5]),
]
THUMBS = [
    ("shot_hid.png", "HID passthrough"),
    ("shot_ssh.png", "SSH terminal"),
    ("shot_agent_task.png", "AI Agent"),
]
CHAIN = "Cardputer-Adv \u2192 BLE \u2192 Openterface KeyMod \u2192 USB target"


def _glow(arr, cx, cy, radius, color, strength):
    h, w = arr.shape[:2]
    yy, xx = np.ogrid[:h, :w]
    d = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2).astype(np.float32)
    fall = np.clip(1.0 - d / radius, 0.0, 1.0) ** 2 * strength
    for i in range(3):
        arr[:, :, i] += fall * color[i]


def background(W, H):
    w, h = W * S, H * S
    top = np.array(BG_TOP, np.float32)
    bot = np.array(BG_BOT, np.float32)
    t = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None, None]
    arr = np.repeat(top[None, None, :] * (1.0 - t) + bot[None, None, :] * t, w, axis=1)
    arr = arr.copy()
    _glow(arr, w * 0.76, h * 0.34, w * 0.46, (29, 77, 255), 0.50)
    _glow(arr, w * 0.97, h * 0.92, w * 0.34, (8, 145, 178), 0.34)
    _glow(arr, w * 0.03, h * 1.02, w * 0.26, (249, 115, 22), 0.16)
    arr = np.clip(arr, 0, 255).astype(np.uint8)
    im = Image.fromarray(arr, "RGB").convert("RGBA")

    grid = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    gd = ImageDraw.Draw(grid)
    step = 48 * S
    for x in range(0, w, step):
        gd.line([(x, 0), (x, h)], fill=(130, 160, 220, 16), width=S)
    for y in range(0, h, step):
        gd.line([(0, y), (w, y)], fill=(130, 160, 220, 16), width=S)
    k = 0
    for x in range(0, w, step):
        for y in range(0, h, step):
            if (x // step) % 3 == 0 and (y // step) % 3 == 0:
                r = 2 * S
                gd.ellipse([x - r, y - r, x + r, y + r], fill=(150, 185, 255, 70))
        k += 1
    im.alpha_composite(grid)
    return im


def face(size, index=0):
    return ImageFont.truetype(AV, int(round(size * S)), index=index)


def text(d, x, y, s, size, color, index=0, anchor="la", mono=False):
    f = ImageFont.truetype(MONO, int(round(size * S)), index=0) if mono else face(size, index)
    d.text((x * S, y * S), s, font=f, fill=color, anchor=anchor)
    return d.textlength(s, font=f) / S


def pill(d, x, y, s, size, fg, bg, padx=18, h=None, index=0, radius=None):
    f = face(size, index)
    tw = d.textlength(s, font=f) / S
    h = h or (size + 20)
    w = tw + padx * 2
    r = (h / 2) if radius is None else radius
    d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], radius=r * S, fill=bg)
    d.text(((x + w / 2) * S, (y + h / 2) * S), s, font=f, fill=fg, anchor="mm")
    return w


def chip(d, x, y, s, dot, size=22, h=48, padx=20):
    f = face(size, 2)
    tw = d.textlength(s, font=f) / S
    w = padx + 11 + 11 + tw + padx
    d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], radius=(h / 2) * S,
                        fill=CHIP_BG, outline=CHIP_LINE, width=S)
    cy = y + h / 2
    d.ellipse([(x + padx) * S, (cy - 5.5) * S, (x + padx + 11) * S, (cy + 5.5) * S], fill=dot)
    d.text(((x + padx + 11 + 11) * S, cy * S), s, font=f, fill=CHIP_TXT, anchor="lm")
    return w


def shadow(im, box, radius, blur=22, alpha=170, dy=14):
    x, y, w, h = box
    layer = Image.new("RGBA", im.size, (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    ld.rounded_rectangle([(x - 8) * S, (y - 4 + dy) * S, (x + w + 8) * S, (y + h + dy) * S],
                         radius=radius * S, fill=(1, 5, 14, alpha))
    layer = layer.filter(ImageFilter.GaussianBlur(blur * S))
    im.alpha_composite(layer)


def card(im, path, x, y, w, h, radius, border=2, border_col=CARD_LINE):
    src = Image.open(path).convert("RGB").resize((w * S, h * S), Image.LANCZOS)
    mask = Image.new("L", (w * S, h * S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, w * S - 1, h * S - 1], radius=radius * S, fill=255)
    im.paste(src, (x * S, y * S), mask)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([x * S, y * S, (x + w) * S - 1, (y + h) * S - 1], radius=radius * S,
                        outline=border_col, width=border * S)


def chip_rows(d, x0, y0, col_gap, row_gap, col_w):
    for i, (label, dot) in enumerate(CHIPS):
        col, row = (0, i) if i < 3 else (1, i - 3)
        x = x0 + col * (col_w + col_gap)
        y = y0 + row * (48 + row_gap)
        chip(d, x, y, label, dot)


def save(im, W, H, name):
    out = im.convert("RGB").resize((W, H), Image.LANCZOS)
    p = OUT / name
    out.save(p, optimize=True)
    print(name, out.size, p.stat().st_size, "bytes")


def cover_16x9():
    W, H = 1600, 900
    im = background(W, H)
    d = ImageDraw.Draw(im)
    x0 = 92

    # title block (top-left corner stays free: M5Burner overlays a version
    # badge there when the cover is shown as a card)
    text(d, x0 - 4, 150, "KeyCmd", 172, WHITE, index=0)
    y = 150 + 196
    d.rounded_rectangle([x0 * S, y * S, (x0 + 112) * S, (y + 9) * S], radius=5 * S, fill=ORANGE)
    y += 38
    text(d, x0, y, "OPENTERFACE KEYMOD CONTROLLER", 20, (251, 146, 60), index=2)
    y += 34
    text(d, x0, y, "A pocket KVM console for any target PC.", 38, (241, 245, 249), index=2)
    y += 54
    text(d, x0, y, CHAIN, 21, MUTED, mono=True)

    # feature chips, two columns
    chip_rows(d, x0, 534, col_gap=22, row_gap=14, col_w=318)

    # right visual: render card + three real screens
    cx, cy, cw, ch = 856, 86, 664, 498
    shadow(im, (cx, cy, cw, ch), 26)
    card(im, RENDER, cx, cy, cw, ch, 26)
    d = ImageDraw.Draw(im)
    tw_, th_, gap = 208, 117, 16
    row_w = 3 * tw_ + 2 * gap
    tx0 = cx + (cw - row_w) // 2
    ty = cy + ch + 28
    for i, (fn, label) in enumerate(THUMBS):
        tx = tx0 + i * (tw_ + gap)
        shadow(im, (tx, ty, tw_, th_), 10, blur=10, alpha=130, dy=6)
        card(im, SHOTS / fn, tx, ty, tw_, th_, 10)
        d = ImageDraw.Draw(im)
        d.text(((tx + tw_ / 2) * S, (ty + th_ + 16) * S), label, font=face(19, 5),
               fill=MUTED, anchor="ma")

    # footer-safe: bottom-left stays dark for the M5Burner detail overlay title
    save(im, W, H, "cover-16x9.png")


def cover_4x3():
    W, H = 1440, 1080
    im = background(W, H)
    d = ImageDraw.Draw(im)
    x0 = 72

    text(d, x0 - 4, 148, "KeyCmd", 146, WHITE, index=0)
    y = 148 + 168
    d.rounded_rectangle([x0 * S, y * S, (x0 + 100) * S, (y + 8) * S], radius=4 * S, fill=ORANGE)
    y += 34
    text(d, x0, y, "OPENTERFACE KEYMOD CONTROLLER", 19, (251, 146, 60), index=2)
    y += 32
    text(d, x0, y, "A pocket KVM console", 38, (241, 245, 249), index=2)
    y += 48
    text(d, x0, y, "for any target PC.", 38, (241, 245, 249), index=2)
    y += 66
    text(d, x0, y, "Cardputer-Adv \u2192 BLE \u2192 KeyMod \u2192 USB target", 20, MUTED, mono=True)

    # chips 2 x 3 under the text
    chip_rows(d, x0, 566, col_gap=20, row_gap=14, col_w=310)

    # right render card
    cx, cy, cw, ch = 756, 104, 612, 459
    shadow(im, (cx, cy, cw, ch), 24)
    card(im, RENDER, cx, cy, cw, ch, 24)
    d = ImageDraw.Draw(im)
    tw_, th_, gap = 232, 130, 18
    row_w = 3 * tw_ + 2 * gap
    tx0 = (W - row_w) // 2
    ty = 744
    for i, (fn, label) in enumerate(THUMBS):
        tx = tx0 + i * (tw_ + gap)
        shadow(im, (tx, ty, tw_, th_), 10, blur=10, alpha=130, dy=6)
        card(im, SHOTS / fn, tx, ty, tw_, th_, 10)
        d = ImageDraw.Draw(im)
        d.text(((tx + tw_ / 2) * S, (ty + th_ + 18) * S), label, font=face(20, 5),
               fill=MUTED, anchor="ma")

    save(im, W, H, "cover-4x3.png")


if __name__ == "__main__":
    cover_16x9()
    cover_4x3()
