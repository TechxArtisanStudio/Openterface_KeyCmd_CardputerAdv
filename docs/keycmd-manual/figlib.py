#!/usr/bin/env python3
"""Small PIL drawing helpers for the KeyCmd manual figures."""
from PIL import Image, ImageDraw, ImageFont

CN = "/System/Library/Fonts/Hiragino Sans GB.ttc"
MONO = "/System/Library/Fonts/Menlo.ttc"

BG = (244, 247, 251)
CARD = (255, 255, 255)
INK = (15, 23, 42)
MUTED = (91, 103, 121)
BLUE = (37, 99, 235)
GREEN = (5, 150, 105)
AMBER = (217, 119, 6)
RED = (220, 38, 38)
VIOLET = (124, 58, 237)
CYAN = (8, 145, 178)
LINE = (203, 213, 225)
SOFT_BLUE = (219, 234, 254)
SOFT_GREEN = (209, 250, 229)
SOFT_AMBER = (254, 243, 199)
SOFT_RED = (254, 226, 226)
SOFT_V = (237, 233, 254)
SOFT_CYAN = (207, 250, 254)
TERM = (11, 18, 32)
TERM_BAR = (30, 41, 59)
TERM_TXT = (226, 232, 240)
TERM_DIM = (148, 163, 184)
TERM_GRN = (52, 211, 153)
TERM_CYAN = (34, 211, 238)
TERM_AMB = (251, 191, 36)

_cache = {}


def font(size, bold=False, mono=False):
    key = (size, bold, mono)
    if key in _cache:
        return _cache[key]
    if mono:
        f = ImageFont.truetype(MONO, size, index=1 if bold else 0)
    else:
        f = ImageFont.truetype(CN, size, index=2 if bold else 0)
    _cache[key] = f
    return f


def canvas(w, h, bg=BG):
    im = Image.new("RGB", (w, h), bg)
    return im, ImageDraw.Draw(im)


def tw(draw, s, f):
    return draw.textlength(s, font=f)


def text(draw, xy, s, size=22, color=INK, bold=False, mono=False, anchor="la", spacing=6):
    f = font(size, bold, mono)
    draw.multiline_text(xy, s, font=f, fill=color, anchor=anchor, spacing=spacing)


def wrap_lines(draw, s, f, maxw):
    """Greedy wrap that works for CJK (break anywhere) and keeps ASCII words."""
    lines = []
    for raw in s.split("\n"):
        if not raw:
            lines.append("")
            continue
        cur = ""
        i = 0
        n = len(raw)
        while i < n:
            ch = raw[i]
            # keep ASCII word together when possible
            if ch.isascii() and (ch.isalnum() or ch in "_-./:@#+*[]()<>="):
                j = i
                while j < n and raw[j].isascii() and (raw[j].isalnum() or raw[j] in "_-./:@#+*[]()<>="):
                    j += 1
                token = raw[i:j]
                if draw.textlength(cur + token, font=f) <= maxw or not cur:
                    cur += token
                    i = j
                    continue
                lines.append(cur.rstrip())
                cur = ""
                continue
            if draw.textlength(cur + ch, font=f) <= maxw or not cur:
                cur += ch
                i += 1
            else:
                lines.append(cur.rstrip())
                cur = ""
                i += 1
        if cur:
            lines.append(cur.rstrip())
    return lines


def paragraph(draw, x, y, s, size=22, color=INK, maxw=600, line_h=None, bold=False, mono=False):
    f = font(size, bold, mono)
    if line_h is None:
        line_h = int(size * 1.55)
    lines = wrap_lines(draw, s, f, maxw)
    for i, ln in enumerate(lines):
        draw.text((x, y + i * line_h), ln, font=f, fill=color)
    return y + len(lines) * line_h


def rrect(draw, box, fill=CARD, outline=None, width=2, r=18):
    draw.rounded_rectangle(box, radius=r, fill=fill, outline=outline, width=width)


def pill(draw, x, y, s, size=20, fg=INK, bg=SOFT_BLUE, padx=14, pady=7, bold=False, mono=False, outline=None):
    f = font(size, bold, mono)
    w = int(draw.textlength(s, font=f)) + padx * 2
    h = size + pady * 2 + 4
    draw.rounded_rectangle((x, y, x + w, y + h), radius=h // 2, fill=bg, outline=outline, width=2 if outline else 0)
    draw.text((x + padx, y + pady + 1), s, font=f, fill=fg)
    return w, h


def badge(draw, cx, cy, n, fill=BLUE, r=17, size=20, fg=(255, 255, 255)):
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)
    f = font(size, True)
    s = str(n)
    w = draw.textlength(s, font=f)
    bbox = f.getbbox(s)
    h = bbox[3] - bbox[1]
    draw.text((cx - w / 2, cy - h / 2 - bbox[1] + 1), s, font=f, fill=fg)


def arrow(draw, p1, p2, color=BLUE, width=4, head=14, dash=None):
    import math
    x1, y1 = p1
    x2, y2 = p2
    ang = math.atan2(y2 - y1, x2 - x1)
    bx = x2 - head * math.cos(ang)
    by = y2 - head * math.sin(ang)
    if dash:
        dist = math.hypot(x2 - x1, y2 - y1)
        n = int(dist // (dash * 2))
        for i in range(n + 1):
            t0 = (i * 2 * dash) / dist
            t1 = min(1.0, ((i * 2 + 1) * dash) / dist)
            if t0 >= 1:
                break
            draw.line((x1 + (x2 - x1) * t0, y1 + (y2 - y1) * t0, x1 + (x2 - x1) * t1, y1 + (y2 - y1) * t1), fill=color, width=width)
    else:
        draw.line((x1, y1, bx, by), fill=color, width=width)
    a1 = ang + math.radians(152)
    a2 = ang - math.radians(152)
    p_a = (x2 + head * 0.9 * math.cos(a1), y2 + head * 0.9 * math.sin(a1))
    p_b = (x2 + head * 0.9 * math.cos(a2), y2 + head * 0.9 * math.sin(a2))
    draw.polygon([(x2, y2), p_a, p_b], fill=color)


def check_mark(draw, cx, cy, color=GREEN, r=12, width=4):
    draw.line((cx - r * 0.55, cy, cx - r * 0.1, cy + r * 0.45, cx + r * 0.65, cy - r * 0.45), fill=color, width=width, joint="curve")


def screenshot(cv, path, x, y, width=None, border=True, pad=5, outline=(203, 213, 225)):
    im = Image.open(path).convert("RGB")
    if width and im.width != width:
        h = int(im.height * width / im.width)
        im = im.resize((width, h), Image.LANCZOS)
    if border:
        d = ImageDraw.Draw(cv)
        d.rounded_rectangle((x - pad, y - pad, x + im.width + pad, y + im.height + pad), radius=10, fill=(255, 255, 255), outline=outline, width=2)
    cv.paste(im, (x, y))
    return im.size


def terminal(cv, draw, x, y, w, lines, title="终端", size=19, line_h=None, pad=22, bar_h=38, min_h=None):
    """lines: list of str or (str, color) or list of (str,color) segments."""
    if line_h is None:
        line_h = int(size * 1.5)
    f = font(size, False, True)
    # compute wrapped display lines
    inner_w = w - pad * 2
    disp = []
    for ln in lines:
        if isinstance(ln, str):
            segs = [(ln, TERM_TXT)]
        elif isinstance(ln, tuple) and len(ln) == 2 and isinstance(ln[0], str) and isinstance(ln[1], tuple):
            segs = [ln]
        else:
            segs = ln
        # merge text to check width; if too wide, shrink/wrap crudely by chars
        plain = "".join(s for s, _ in segs)
        if draw.textlength(plain, font=f) <= inner_w:
            disp.append(segs)
        else:
            # wrap plain text preserving simple colors char-by-char by accumulating segments
            cur = []
            curw = 0
            for s, c in segs:
                for ch in s:
                    cw = draw.textlength(ch, font=f)
                    if curw + cw > inner_w and cur:
                        disp.append(cur)
                        cur = []
                        curw = 0
                    if cur and cur[-1][1] == c:
                        cur[-1] = (cur[-1][0] + ch, c)
                    else:
                        cur.append((ch, c))
                    curw += cw
            if cur:
                disp.append(cur)
    h = bar_h + pad + len(disp) * line_h + pad
    if min_h:
        h = max(h, min_h)
    rrect(draw, (x, y, x + w, y + h), fill=TERM, r=16)
    draw.rounded_rectangle((x, y, x + w, y + bar_h), radius=16, fill=TERM_BAR)
    draw.rectangle((x, y + bar_h - 14, x + w, y + bar_h), fill=TERM_BAR)
    for i, c in enumerate([(248, 113, 113), (251, 191, 36), (52, 211, 153)]):
        draw.ellipse((x + 18 + i * 22, y + 13, x + 30 + i * 22, y + 25), fill=c)
    draw.text((x + 92, y + 8), title, font=font(16, False, False), fill=TERM_DIM)
    yy = y + bar_h + pad
    for segs in disp:
        xx = x + pad
        for s, c in segs:
            draw.text((xx, yy), s, font=f, fill=c)
            xx += draw.textlength(s, font=f)
        yy += line_h
    return h


def section_head(cv, draw, w, title, subtitle=None, tag=None, tag_color=BLUE):
    draw.rectangle((0, 0, w, 96), fill=(255, 255, 255))
    draw.line((0, 96, w, 96), fill=LINE, width=2)
    x = 44
    if tag:
        f = font(20, True)
        twd = int(draw.textlength(tag, font=f)) + 28
        draw.rounded_rectangle((x, 28, x + twd, 68), radius=10, fill=tag_color)
        draw.text((x + 14, 32), tag, font=f, fill=(255, 255, 255))
        x += twd + 18
    text(draw, (x, 22), title, 32, INK, bold=True)
    if subtitle:
        text(draw, (x, 62), subtitle, 18, MUTED)


def cmd_strip(draw, x, y, w, lines, size=17, pad_x=14, pad_y=10, line_h=None, fill=(15, 23, 42)):
    if line_h is None:
        line_h = int(size * 1.45)
    h = pad_y * 2 + len(lines) * line_h
    draw.rounded_rectangle((x, y, x + w, y + h), radius=10, fill=fill)
    f = font(size, False, True)
    yy = y + pad_y
    for ln in lines:
        if isinstance(ln, tuple):
            s, c = ln
        else:
            s, c = ln, TERM_TXT
        draw.text((x + pad_x, yy), s, font=f, fill=c)
        yy += line_h
    return h
