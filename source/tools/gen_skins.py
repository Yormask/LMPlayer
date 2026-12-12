#!/usr/bin/env python3
"""Generate original classic-format (.wsz) skins in 2000s styles.

Every sprite sheet of the classic skin format is drawn from a palette, so the
skins are new artwork that any classic-skin player can load.
"""
import io, os, random, sys, zipfile
from PIL import Image, ImageDraw

# ---------- 4x5 pixel font (drawn in a 5x6 cell) ----------
G = {
 'A': ['.##.','#..#','####','#..#','#..#'], 'B': ['###.','#..#','###.','#..#','###.'], 'C': ['.###','#...','#...','#...','.###'],
 'D': ['###.','#..#','#..#','#..#','###.'], 'E': ['####','#...','###.','#...','####'], 'F': ['####','#...','###.','#...','#...'],
 'G': ['.###','#...','#.##','#..#','.###'], 'H': ['#..#','#..#','####','#..#','#..#'], 'I': ['###.','.#..','.#..','.#..','###.'],
 'J': ['..##','...#','...#','#..#','.##.'], 'K': ['#..#','#.#.','##..','#.#.','#..#'], 'L': ['#...','#...','#...','#...','####'],
 'M': ['#..#','####','####','#..#','#..#'], 'N': ['#..#','##.#','#.##','#..#','#..#'], 'O': ['.##.','#..#','#..#','#..#','.##.'],
 'P': ['###.','#..#','###.','#...','#...'], 'Q': ['.##.','#..#','#..#','#.#.','.#.#'], 'R': ['###.','#..#','###.','#.#.','#..#'],
 'S': ['.###','#...','.##.','...#','###.'], 'T': ['###.','.#..','.#..','.#..','.#..'], 'U': ['#..#','#..#','#..#','#..#','.##.'],
 'V': ['#..#','#..#','#..#','.##.','.##.'], 'W': ['#..#','#..#','####','####','#..#'], 'X': ['#..#','#..#','.##.','#..#','#..#'],
 'Y': ['#.#.','#.#.','.#..','.#..','.#..'], 'Z': ['####','...#','.##.','#...','####'],
 '0': ['.##.','#..#','#.##','##.#','.##.'], '1': ['.#..','##..','.#..','.#..','###.'], '2': ['###.','...#','.##.','#...','####'],
 '3': ['###.','...#','.##.','...#','###.'], '4': ['#..#','#..#','####','...#','...#'], '5': ['####','#...','###.','...#','###.'],
 '6': ['.##.','#...','###.','#..#','.##.'], '7': ['####','...#','..#.','.#..','.#..'], '8': ['.##.','#..#','.##.','#..#','.##.'],
 '9': ['.##.','#..#','.###','...#','.##.'], '"': ['#.#.','#.#.','....','....','....'], '@': ['.##.','#.##','#.##','#...','.##.'],
 ' ': ['....']*5, '…': ['....','....','....','....','#.#.'], '.': ['....','....','....','....','#...'], ':': ['....','#...','....','#...','....'],
 '(': ['.#..','#...','#...','#...','.#..'], ')': ['#...','.#..','.#..','.#..','#...'], '-': ['....','....','###.','....','....'],
 "'": ['#...','#...','....','....','....'], '!': ['#...','#...','#...','....','#...'], '_': ['....','....','....','....','####'],
 '+': ['....','.#..','###.','.#..','....'], '\\': ['#...','#...','.#..','..#.','..#.'], '/': ['..#.','..#.','.#..','#...','#...'],
 '[': ['##..','#...','#...','#...','##..'], ']': ['##..','.#..','.#..','.#..','##..'], '^': ['.#..','#.#.','....','....','....'],
 '&': ['.#..','#.#.','.#..','#.#.','.#.#'], '%': ['#..#','...#','.##.','#...','#..#'], ',': ['....','....','....','.#..','#...'],
 '=': ['....','###.','....','###.','....'], '$': ['.###','##..','.##.','..##','###.'], '#': ['.#.#','####','.#.#','####','.#.#'],
 'Å': ['.##.','.##.','#..#','####','#..#'], 'Ö': ['#..#','.##.','#..#','#..#','.##.'], 'Ä': ['#..#','.##.','#..#','####','#..#'],
 '?': ['###.','...#','.##.','....','.#..'], '*': ['....','#.#.','.#..','#.#.','....'],
}
ROW0 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ"@'
ROW1 = '0123456789….:()-\'!_+\\/[]^&%,=$#'
ROW2 = 'ÅÖÄ?*'

def hx(c):
    c = c.lstrip('#'); return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))
def mix(a, b, t):
    a, b = (hx(a) if isinstance(a, str) else a), (hx(b) if isinstance(b, str) else b)
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))
def lighten(c, t): return mix(c, (255, 255, 255), t)
def darken(c, t): return mix(c, (0, 0, 0), t)
def C(c): return hx(c) if isinstance(c, str) else c

def ptext(img, x, y, s, col, adv=5):
    px = img.load(); col = C(col)
    for i, ch in enumerate(s.upper()):
        g = G.get(ch, G['?'])
        for r, row in enumerate(g):
            for cx, v in enumerate(row):
                xx, yy = x + i * adv + cx, y + r
                if v == '#' and 0 <= xx < img.width and 0 <= yy < img.height: px[xx, yy] = col
def twidth(s, adv=5): return len(s) * adv - 1

def vgrad(img, box, c1, c2):
    x0, y0, x1, y1 = box; d = ImageDraw.Draw(img); h = max(1, y1 - y0)
    for y in range(y0, y1 + 1): d.line([(x0, y), (x1, y)], fill=mix(c1, c2, (y - y0) / h))
def hgrad(img, box, c1, c2):
    x0, y0, x1, y1 = box; d = ImageDraw.Draw(img); w = max(1, x1 - x0)
    for x in range(x0, x1 + 1): d.line([(x, y0), (x, y1)], fill=mix(c1, c2, (x - x0) / w))
def bevel(img, box, light, dark, w=1):
    d = ImageDraw.Draw(img); x0, y0, x1, y1 = box
    for i in range(w):
        d.line([(x0 + i, y1 - i), (x0 + i, y0 + i), (x1 - i, y0 + i)], fill=C(light))
        d.line([(x0 + i + 1, y1 - i), (x1 - i, y1 - i), (x1 - i, y0 + i + 1)], fill=C(dark))
def recess(img, box, P, fill=None):
    d = ImageDraw.Draw(img)
    if fill is not None: d.rectangle(box, fill=C(fill))
    bevel(img, box, P['lo'], P['hi'])

# ---------- surfaces that sit on the body ----------
def stops_at(stops, t):
    """Colour at t (0..1) along evenly spaced or (pos, colour) gradient stops."""
    st = [s if isinstance(s, tuple) and len(s) == 2 else (i / max(1, len(stops) - 1), s) for i, s in enumerate(stops)]
    t = min(1.0, max(0.0, t))
    for (a, ca), (b, cb) in zip(st, st[1:]):
        if t <= b: return mix(ca, cb, 0 if b == a else (t - a) / (b - a))
    return C(st[-1][1])
def frame_at(P, t): return stops_at(P['frame_stops'], t) if P.get('frame_stops') else mix(P['frame'][0], P['frame'][1], t)
def star_list(w, h, oy):
    rnd = random.Random(1000 + oy * 7 + w * 3 + h); out = []
    for _ in range(w * h // 110): out.append((rnd.randrange(w), rnd.randrange(h), rnd.choice(['#ffffff', '#ffffff', '#ffef7a', '#99ffff']), rnd.random() < .12))
    return out
def body(P, w, h, oy=0, total=116):
    img = Image.new('RGB', (w, h)); st = P.get('body', 'plain'); f0, f1 = P['frame']
    for y in range(h):
        t = (y + oy) / max(1, total - 1); c = frame_at(P, t)
        if st == 'gloss' and (y + oy) < total * .45: c = lighten(c, .18)
        if st == 'pinstripe' and (y + oy) % 2: c = darken(c, .05)
        if st == 'scan' and (y + oy) % 2: c = darken(c, .12)
        ImageDraw.Draw(img).line([(0, y), (w, y)], fill=c)
    if st == 'metal':
        rnd = random.Random(7 + oy); px = img.load()
        for y in range(h):
            k = rnd.uniform(-.06, .06)
            for x in range(w):
                c = px[x, y]; j = k + rnd.uniform(-.02, .02)
                px[x, y] = lighten(c, j) if j > 0 else darken(c, -j)
    if st == 'grid':
        d = ImageDraw.Draw(img); gc = lighten(f0, .09) if P.get('grid') is None else C(P['grid'])
        for x in range(0, w, 8): d.line([(x, 0), (x, h)], fill=gc)
        for y in range(-(oy % 8), h, 8): d.line([(0, y), (w, y)], fill=gc)
    if st == 'hazard':
        px = img.load(); hz = C(P.get('hazard', '#000000'))
        for y in range(h):
            if (y + oy) >= total - 7:
                for x in range(w):
                    if ((x + y + oy) // 4) % 2 == 0: px[x, y] = hz
    if st == 'stripes':
        px = img.load()
        for y in range(h):
            for x in range(w):
                if ((x + y + oy) // 6) % 3 == 0: px[x, y] = darken(px[x, y], .035) if P.get('stripe_dark') else lighten(px[x, y], .07)
    if st == 'stars':
        px = img.load()
        for x, y, col, big in star_list(w, h, oy):
            px[x, y] = C(col)
            if big:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if 0 <= x + dx < w and 0 <= y + dy < h: px[x + dx, y + dy] = mix(col, px[x + dx, y + dy], .5)
    return img

def blend(px, x, y, col, a):
    px[x, y] = mix(px[x, y], col, a)
def wave_rows(x):
    """Light ribbons: (centre, half thickness) of each ribbon at column x."""
    import math
    return [(84 + 9 * math.sin(x / 41 + .3), 7 + 2 * math.sin(x / 57)), (90 + 13 * math.sin(x / 53 + 2.1), 4), (78 + 6 * math.sin(x / 33 + 4.0), 2)]
def swoosh_edges(x):
    def bez(p0, p1, p2, t): return (1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t * t * p2
    t = (x + 20) / 320
    return bez(96, 126, 50, t), bez(110, 138, 68, t)
def deco(img, P):
    """Decorations over the full-window backgrounds (main and equalizer)."""
    d = P.get('deco'); w, h = img.size; px = img.load()
    if d == 'waves':
        for x in range(w):
            for k, (cy, hw) in enumerate(wave_rows(x)):
                for y in range(int(cy - hw), int(cy + hw) + 1):
                    if 0 <= y < h: blend(px, x, y, (255, 255, 255), .10 if k == 0 else .07)
                for y in (int(round(cy - hw)), int(round(cy + hw))):
                    if 0 <= y < h: blend(px, x, y, (255, 255, 255), .35)
    elif d == 'swoosh':
        a0, a1 = P['acc']
        for x in range(w):
            top, bot = swoosh_edges(x); col = mix(a0, a1, x / (w - 1))
            for y in range(max(0, int(top)), min(h, int(bot) + 1)): blend(px, x, y, col, .75)
    elif d == 'aurora':
        for (bx, by, r, col, a) in P['aurora']:
            for y in range(h):
                for x in range(w):
                    q = ((x - bx) ** 2 + (y - by) ** 2) ** .5 / r
                    if q < 1: blend(px, x, y, col, a * (1 - q) ** 2)

def button(P, w, h, pressed=False, on=False):
    img = Image.new('RGB', (w, h)); b0, b1 = P['btn']; shape = P.get('shape', 'bevel')
    if on and P.get('btn_on'): b0, b1 = P['btn_on']
    if pressed: b0, b1 = darken(b1, .08), darken(b0, .15)
    under = body(P, w, h, 88)
    img.paste(under)
    d = ImageDraw.Draw(img)
    if shape == 'outline':
        r = min(w, h) // 2
        if on or pressed:
            mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).rounded_rectangle((0, 0, w - 1, h - 1), r, fill=255)
            face = Image.new('RGB', (w, h)); (hgrad if on else vgrad)(face, (0, 0, w - 1, h - 1), b0, b1); img.paste(face, (0, 0), mask)
        ImageDraw.Draw(img).rounded_rectangle((0, 0, w - 1, h - 1), r, outline=C(P['btn_edge']))
        return img
    if shape in ('flat', 'pill'):
        mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).rounded_rectangle((0, 0, w - 1, h - 1), 4 if shape == 'flat' else min(w, h) // 2, fill=255)
        face = Image.new('RGB', (w, h), C(b1 if pressed else b0)); img.paste(face, (0, 0), mask)
        return img
    if shape == 'cut':
        k = min(5, h // 3); poly = [(k, 0), (w - 1, 0), (w - 1, h - 1 - k), (w - 1 - k, h - 1), (0, h - 1), (0, k)]
        face = Image.new('RGB', (w, h)); vgrad(face, (0, 0, w - 1, h - 1), b0, b1)
        mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).polygon(poly, fill=255); img.paste(face, (0, 0), mask)
        ImageDraw.Draw(img).polygon(poly, outline=C(P['btn_edge'] if not pressed else P['btn_fg']))
        return img
    if shape == 'bevel':
        vgrad(img, (0, 0, w - 1, h - 1), b0, b1)
        if pressed: bevel(img, (0, 0, w - 1, h - 1), P['btn_edge'], lighten(b1, .3))
        else: bevel(img, (0, 0, w - 1, h - 1), lighten(b0, .5), P['btn_edge'])
    else:
        r = 3 if shape == 'round' else min(h, w) // 2
        mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).rounded_rectangle((0, 0, w - 1, h - 1), r, fill=255)
        face = Image.new('RGB', (w, h)); vgrad(face, (0, 0, w - 1, h - 1), b0, b1)
        if shape == 'gel' and not pressed:
            hl = Image.new('RGB', (w, h)); vgrad(hl, (0, 0, w - 1, h - 1), lighten(b0, .6), lighten(b0, .15))
            m2 = Image.new('L', (w, h), 0); ImageDraw.Draw(m2).rounded_rectangle((2, 1, w - 3, h // 2), max(1, r - 2), fill=200)
            face.paste(hl, (0, 0), m2)
        img.paste(face, (0, 0), mask)
        ImageDraw.Draw(img).rounded_rectangle((0, 0, w - 1, h - 1), r, outline=C(P['btn_edge']))
    return img

def icon(img, kind, cx, cy, col, s=1):
    d = ImageDraw.Draw(img); col = C(col)
    if kind == 'play': d.polygon([(cx - 3, cy - 4), (cx - 3, cy + 4), (cx + 4, cy)], fill=col)
    elif kind == 'pause': d.rectangle((cx - 3, cy - 4, cx - 2, cy + 4), fill=col); d.rectangle((cx + 1, cy - 4, cx + 2, cy + 4), fill=col)
    elif kind == 'stop': d.rectangle((cx - 3, cy - 3, cx + 3, cy + 3), fill=col)
    elif kind == 'prev': d.rectangle((cx - 4, cy - 4, cx - 3, cy + 4), fill=col); d.polygon([(cx + 4, cy - 4), (cx + 4, cy + 4), (cx - 2, cy)], fill=col)
    elif kind == 'next': d.rectangle((cx + 3, cy - 4, cx + 4, cy + 4), fill=col); d.polygon([(cx - 4, cy - 4), (cx - 4, cy + 4), (cx + 2, cy)], fill=col)
    elif kind == 'eject': d.polygon([(cx - 4, cy + 1), (cx + 4, cy + 1), (cx, cy - 4)], fill=col); d.rectangle((cx - 4, cy + 3, cx + 4, cy + 4), fill=col)

def save_bmp(img):
    b = io.BytesIO(); img.save(b, 'BMP'); return b.getvalue()

# ---------- sprite sheets ----------
def title_bar(P, sel, label):
        t = Image.new('RGB', (275, 14)); st = P.get('title_style', 'gradient'); t0, t1 = P['title']
        if not sel: t0, t1 = mix(t0, P['frame'][0], .55), mix(t1, P['frame'][0], .55)
        if st == 'hgrad':
            d = ImageDraw.Draw(t)
            for x in range(275):
                c = stops_at(P['title_hstops'], x / 274); d.line([(x, 0), (x, 13)], fill=c if sel else mix(c, P['frame'][0], .55))
            ImageDraw.Draw(t).line([(0, 0), (274, 0)], fill=(255, 255, 255)) if sel else None
        elif st == 'ribbed':
            t.paste(body(P, 275, 14))
            d = ImageDraw.Draw(t)
            for y in range(3, 12, 2): d.line([(6, y), (268, y)], fill=t0); d.line([(6, y + 1), (268, y + 1)], fill=t1)
        elif st == 'gloss':
            vgrad(t, (0, 0, 274, 13), t0, t1); hl = lighten(t0, .25); ImageDraw.Draw(t).rectangle((0, 0, 274, 5), fill=hl)
        elif st == 'flat':
            t.paste(Image.new('RGB', (275, 14), C(t0)))
        elif st == 'minimal':
            t.paste(Image.new('RGB', (275, 14), C(t0))); ImageDraw.Draw(t).rectangle((0, 13, 274, 13), fill=C(P['acc'][1] if sel else t1))
        elif st == 'glitch':
            t.paste(Image.new('RGB', (275, 14), C(t0))); dd = ImageDraw.Draw(t)
            for i in range(5): dd.polygon([(200 + i * 9, 13), (205 + i * 9, 1), (209 + i * 9, 1), (204 + i * 9, 13)], fill=C(t1))
            dd.rectangle((0, 12, 60, 13), fill=C(P['acc'][1])); dd.rectangle((30, 0, 90, 0), fill=C(P['acc'][0]))
        else:
            vgrad(t, (0, 0, 274, 13), lighten(t0, .25), t0); vgrad(t, (0, 4, 274, 13), t0, t1)
        tw = twidth(label); x = (275 - tw) // 2
        if st == 'ribbed': ImageDraw.Draw(t).rectangle((x - 4, 2, x + tw + 3, 12), fill=C(body(P, 1, 14).getpixel((0, 7))))
        fg = P['title_fg'] if sel else mix(P['title_fg'], t0, .45)
        if st == 'glitch' and sel: ptext(t, x - 1, 4, label, P.get('glitch_a', '#00f0ff')); ptext(t, x + 1, 4, label, P.get('glitch_b', '#ff2bd6'))
        if P.get('title_shadow'): ptext(t, x + 1, 5, label, P['title_shadow'])
        ptext(t, x, 4, label, fg)
        return t
def make_titlebar(P):
    img = Image.new('RGB', (344, 87), (0, 0, 0))
    def bar(sel, label): return title_bar(P, sel, label)
    sel, uns = bar(True, P.get('title_text', 'LMPLAYER')), bar(False, P.get('title_text', 'LMPLAYER'))
    for y in (0, 29, 57): img.paste(sel, (27, y))
    for y in (15, 42, 72): img.paste(uns, (27, y))
    def tb(x, y, glyph, pressed):
        b = Image.new('RGB', (9, 9)); bb = P['tbtn']
        vgrad(b, (0, 0, 8, 8), bb[1] if pressed else bb[0], bb[0] if pressed else bb[1])
        ImageDraw.Draw(b).rectangle((0, 0, 8, 8), outline=C(P['btn_edge']))
        d = ImageDraw.Draw(b); col = C(P['tbtn_fg'])
        if glyph == 'x': d.line([(2, 2), (6, 6)], fill=col); d.line([(6, 2), (2, 6)], fill=col)
        elif glyph == '_': d.line([(2, 6), (6, 6)], fill=col)
        elif glyph == 'o': d.rectangle((3, 3, 5, 5), fill=col)
        elif glyph == '^': d.line([(2, 6), (6, 6)], fill=col); d.line([(2, 3), (6, 3)], fill=col)
        img.paste(b, (x, y))
    tb(0, 0, 'o', False); tb(0, 9, 'o', True); tb(9, 0, '_', False); tb(9, 9, '_', True)
    tb(18, 0, 'x', False); tb(18, 9, 'x', True); tb(0, 18, '^', False); tb(9, 18, '^', True)
    cl = body(P, 8, 43, 22); recess(cl, (0, 0, 7, 42), P)
    for i, ch in enumerate('OAIDV'): ptext(cl, 2, 3 + i * 8, ch, P['label'] if 'label_c' not in P else P['label_c'])
    img.paste(cl, (304, 0)); img.paste(cl, (312, 0))
    return img

def make_main(P):
    img = body(P, 275, 116); deco(img, P); d = ImageDraw.Draw(img)
    bevel(img, (0, 0, 274, 115), P['hi'], P['lo'])
    recess(img, (20, 22, 104, 62), P, P['lcd_bg'])
    d.rectangle((72, 30, 73, 31), fill=C(P['lcd_fg'])); d.rectangle((72, 35, 73, 36), fill=C(P['lcd_fg']))
    recess(img, (108, 23, 266, 36), P, P['lcd_bg'])
    recess(img, (108, 40, 127, 50), P, P['lcd_bg']); recess(img, (153, 40, 168, 50), P, P['lcd_bg'])
    lc = P.get('label_c', P['label'])
    ptext(img, 130, 43, 'KBPS', lc); ptext(img, 171, 43, 'KHZ', lc)
    # logo badge
    lg = P['acc']; d.ellipse((254, 92, 265, 103), fill=C(lg[0]), outline=C(P['lo'])); d.ellipse((257, 95, 262, 100), fill=C(lg[1])); d.point((259, 97), fill=C(P['lo']))
    if P.get('tag'): ptext(img, 250 - twidth(P['tag']), 108, P['tag'], mix(lc, P['frame'][1], .45))
    return img

def make_cbuttons(P):
    img = Image.new('RGB', (136, 36))
    for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next']):
        w = 22 if k == 'next' else 23
        for pr in (0, 1):
            b = button(P, w, 18, pr); icon(b, k, w // 2 + pr, 9 + pr, P['btn_fg']); img.paste(b, (i * 23, pr * 18))
    for pr in (0, 1):
        b = button(P, 22, 16, pr); icon(b, 'eject', 11 + pr, 8 + pr, P['btn_fg']); img.paste(b, (114, pr * 16))
    return img

SEG = {'a': [(2, 0, 6, 1)], 'b': [(7, 2, 8, 5)], 'c': [(7, 7, 8, 10)], 'd': [(2, 11, 6, 12)], 'e': [(0, 7, 1, 10)], 'f': [(0, 2, 1, 5)], 'g': [(2, 5, 6, 6)]}
DIG = ['abcdef', 'bc', 'abged', 'abgcd', 'fgbc', 'afgcd', 'afgedc', 'abc', 'abcdefg', 'abcdfg']
def make_numbers(P):
    img = Image.new('RGB', (108, 13), C(P['lcd_bg'])); d = ImageDraw.Draw(img)
    for n in range(11):
        x0 = n * 9; lit = DIG[n] if n < 10 else ''
        for s, rects in SEG.items():
            for (a, b, c, e) in rects: d.rectangle((x0 + a, b, x0 + c, e), fill=C(P['lcd_fg'] if s in lit else P['lcd_dim']))
    return img

def make_text(P):
    img = Image.new('RGB', (155, 18), C(P['lcd_bg']))
    for r, row in enumerate((ROW0, ROW1, ROW2)):
        for i, ch in enumerate(row): ptext(img, i * 5, r * 6, ch, P['lcd_fg'])
    return img

def make_playpaus(P):
    img = Image.new('RGB', (42, 9), C(P['lcd_bg'])); d = ImageDraw.Draw(img); f = C(P['lcd_fg'])
    d.polygon([(2, 1), (2, 7), (6, 4)], fill=f)
    d.rectangle((10, 1, 11, 7), fill=f); d.rectangle((14, 1, 15, 7), fill=f)
    d.rectangle((20, 2, 24, 6), fill=f)
    d.line([(37, 1), (37, 7)], fill=C(P['lcd_dim'])); d.line([(40, 1), (40, 7)], fill=f)
    return img

def make_monoster(P):
    img = Image.new('RGB', (58, 24)); lc = P.get('label_c', P['label'])
    for row, lit in ((0, True), (12, False)):
        s = body(P, 29, 12, 41); ptext(s, 0, 4, 'STEREO', P['acc'][1] if lit else mix(lc, P['frame'][1], .6)); img.paste(s, (0, row))
        m = body(P, 27, 12, 41); ptext(m, 4, 4, 'MONO', P['acc'][1] if lit else mix(lc, P['frame'][1], .6)); img.paste(m, (29, row))
    return img

def thumb(P, w, h, pressed=False):
    t = Image.new('RGB', (w, h)); a, b = P['thumb']
    if pressed: a, b = darken(b, .1), darken(a, .1)
    if P.get('thumb_style') == 'pill':
        t.paste(body(P, w, h, 60)); m = Image.new('L', (w, h), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, w - 1, h - 1), min(w, h) // 2, fill=255)
        f = Image.new('RGB', (w, h)); vgrad(f, (0, 0, w - 1, h - 1), a, b); t.paste(f, (0, 0), m); return t
    vgrad(t, (0, 0, w - 1, h - 1), a, b); ImageDraw.Draw(t).rectangle((0, 0, w - 1, h - 1), outline=C(P['btn_edge']))
    d = ImageDraw.Draw(t); g = darken(b, .35)
    for k in (-2, 0, 2): d.line([(w // 2 + k, 2), (w // 2 + k, h - 3)], fill=g)
    return t

def make_posbar(P):
    img = Image.new('RGB', (307, 10)); img.paste(body(P, 248, 10, 72), (0, 0))
    recess(img, (0, 3, 247, 6), P, P['lcd_bg'])
    img.paste(thumb(P, 29, 10), (248, 0)); img.paste(thumb(P, 29, 10, True), (278, 0))
    return img

def make_volume(P, bal=False):
    img = Image.new('RGB', (68, 433), C(P['frame'][1]))
    for i in range(28):
        f = body(P, 68, 15, 57); t = i / 27
        if bal:
            recess(f, (9, 4, 46, 8), P, P['lcd_bg']); dd = ImageDraw.Draw(f); w = int(round(t * 18))
            if w: dd.rectangle((28 - w, 5, 27 + w, 7), fill=mix(P['acc'][0], P['acc'][1], t))
            dd.line([(27, 3), (27, 9)], fill=C(P['hi']))
        else:
            recess(f, (0, 4, 67, 8), P, P['lcd_bg']); w = int(round(t * 66))
            if w: hgrad(f, (1, 5, w, 7), P['acc'][0], mix(P['acc'][0], P['acc'][1], t))
        img.paste(f, (0, i * 15))
    img.paste(thumb(P, 14, 11), (15, 422)); img.paste(thumb(P, 14, 11, True), (0, 422))
    return img

def led_button(P, w, h, label, on, pressed):
    b = button(P, w, h, pressed, on); d = ImageDraw.Draw(b)
    lc = P['acc'][1] if on else darken(P['btn'][1], .25)
    d.rectangle((3, h // 2 - 1, 5, h // 2 + 1), fill=C(lc))
    ptext(b, 8 + (1 if pressed else 0), (h - 5) // 2 + (1 if pressed else 0), label, P['btn_fg'])
    return b

def make_shufrep(P):
    img = Image.new('RGB', (92, 85))
    for r, (on, pr) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
        img.paste(led_button(P, 28, 15, 'REP', on, pr), (0, r * 15)); img.paste(led_button(P, 47, 15, 'SHUFFLE', on, pr), (28, r * 15))
    for x, lab in ((0, 'EQ'), (23, 'PL')):
        img.paste(led_button(P, 23, 12, lab, 0, 0), (x, 61)); img.paste(led_button(P, 23, 12, lab, 1, 0), (x, 73))
        img.paste(led_button(P, 23, 12, lab, 0, 1), (x + 46, 61)); img.paste(led_button(P, 23, 12, lab, 1, 1), (x + 46, 73))
    return img

def make_eqmain(P, tb):
    img = Image.new('RGB', (275, 315), C(P['frame'][1]))
    bg = body(P, 275, 116); deco(bg, P); bevel(bg, (0, 0, 274, 115), P['hi'], P['lo']); lc = P.get('label_c', P['label'])
    recess(bg, (85, 16, 199, 36), P, P['lcd_bg'])
    for x in [21] + [78 + 18 * i for i in range(10)]: recess(bg, (x - 1, 37, x + 14, 101), P)
    ptext(bg, 15, 105, 'PREAMP', lc)
    for i, lab in enumerate(['60', '170', '310', '600', '1K', '3K', '6K', '12K', '14K', '16K']): ptext(bg, 78 + 18 * i + 7 - twidth(lab) // 2, 105, lab, lc)
    ptext(bg, 42, 39, '+12DB', lc); ptext(bg, 47, 67, '+0DB', lc); ptext(bg, 42, 95, '-12DB', lc)
    img.paste(bg, (0, 0))
    lab = P.get('eq_label', 'EQUALIZER')
    t = tb.crop((27, 0, 302, 14)).copy(); u = tb.crop((27, 15, 302, 29)).copy()
    for im, sel in (((t, True), (u, False)) if P.get('title_style') != 'hgrad' else ()):
        cx = (275 - twidth(P.get('title_text', 'LMPLAYER'))) // 2; ImageDraw.Draw(im).rectangle((cx - 3, 3, 275 - cx + 2, 10), fill=im.getpixel((2, 7)))
        ptext(im, (275 - twidth(lab)) // 2, 4, lab, P['title_fg'] if sel else mix(P['title_fg'], P['title'][0], .45))
    if P.get('title_style') == 'hgrad': t, u = title_bar(P, True, lab), title_bar(P, False, lab)
    img.paste(t, (0, 134)); img.paste(u, (0, 149))
    img.paste(tb.crop((18, 0, 27, 9)), (0, 116)); img.paste(tb.crop((18, 9, 27, 18)), (0, 125))
    for (x, on, pr) in ((10, 0, 0), (128, 0, 1), (69, 1, 0), (187, 1, 1)): img.paste(led_button(P, 26, 12, 'ON', on, pr), (x, 119))
    for (x, on, pr) in ((36, 0, 0), (95, 1, 0), (154, 0, 1), (213, 1, 1)): img.paste(led_button(P, 32, 12, 'AUTO', on, pr), (x, 119))
    for i in range(28):
        f = Image.new('RGB', (14, 63), C(P['lcd_bg'])); d = ImageDraw.Draw(f); t = i / 27; top = int(round((1 - t) * 56)) + 3
        d.rectangle((5, 2, 8, 60), fill=C(P['lcd_dim']))
        vc = P['vis']
        for y in range(top, 61): d.line([(5, y), (8, y)], fill=C(vc[int((y - 2) / 59 * 15)]))
        d.line([(3, 31), (10, 31)], fill=C(P['lcd_fg']))
        img.paste(f, (13 + (i % 14) * 15, 164 + (i // 14) * 65))
    img.paste(thumb(P, 11, 11), (0, 164)); img.paste(thumb(P, 11, 11, True), (0, 176))
    for pr in (0, 1):
        b = button(P, 44, 12, pr); ptext(b, (44 - twidth('PRESETS')) // 2 + pr, 4 + pr, 'PRESETS', P['btn_fg']); img.paste(b, (224, 164 + pr * 12))
    g = Image.new('RGB', (113, 19), C(P['lcd_bg'])); d = ImageDraw.Draw(g)
    for x in range(0, 113, 4): d.point((x, 9), fill=C(P['lcd_dim']))
    img.paste(g, (0, 294))
    for y in range(19): img.putpixel((115, 294 + y), C(P['vis'][int(y / 18 * 15)]))
    for x in range(113): img.putpixel((x, 314), C(P['lcd_dim']))
    return img

def make_pledit(P, tb):
    img = Image.new('RGB', (280, 186), C(P['frame'][1]))
    def top(w, sel, kind):
        t = Image.new('RGB', (w, 20)); t0, t1 = P['title']
        if not sel: t0, t1 = mix(t0, P['frame'][0], .55), mix(t1, P['frame'][0], .55)
        t.paste(body(P, w, 20))
        d = ImageDraw.Draw(t)
        if P.get('title_style') == 'ribbed':
            for y in range(6, 15, 2): d.line([(0, y), (w, y)], fill=t0); d.line([(0, y + 1), (w, y + 1)], fill=t1)
        else:
            vgrad(t, (0, 3, w - 1, 16), lighten(t0, .2), t1)
        d.line([(0, 0), (w, 0)], fill=C(P['hi'])); d.line([(0, 19), (w, 19)], fill=C(P['lo']))
        if kind == 'l': d.line([(0, 0), (0, 19)], fill=C(P['hi']))
        if kind == 'r': d.line([(w - 1, 0), (w - 1, 19)], fill=C(P['lo']))
        if kind == 'title':
            lab = P.get('pl_label', 'PLAYLIST'); tw = twidth(lab); x = (w - tw) // 2
            d.rectangle((x - 4, 5, x + tw + 3, 15), fill=body(P, 1, 20).getpixel((0, 10)) if P.get('title_style') == 'ribbed' else C(t0))
            ptext(t, x, 8, lab, P['title_fg'] if P.get('title_style') != 'ribbed' else P.get('label_c', P['label']))
        return t
    for sel, y in ((True, 0), (False, 21)):
        img.paste(top(25, sel, 'l'), (0, y)); img.paste(top(100, sel, 'title'), (26, y)); img.paste(top(25, sel, 'm'), (127, y)); img.paste(top(25, sel, 'r'), (153, y))
    img.paste(tb.crop((18, 0, 27, 9)), (153 + 14, 3)); img.paste(tb.crop((18, 9, 27, 18)), (52, 42))
    l = body(P, 12, 29, 40, 232); ImageDraw.Draw(l).line([(0, 0), (0, 28)], fill=C(P['hi'])); ImageDraw.Draw(l).line([(11, 0), (11, 28)], fill=C(P['lo'])); img.paste(l, (0, 42))
    r = body(P, 20, 29, 40, 232); d = ImageDraw.Draw(r); d.line([(0, 0), (0, 28)], fill=C(P['hi'])); d.line([(19, 0), (19, 28)], fill=C(P['lo'])); d.rectangle((5, 0, 13, 28), fill=C(P['lcd_bg'])); img.paste(r, (31, 42))
    img.paste(thumb(P, 8, 18), (52, 53)); img.paste(thumb(P, 8, 18, True), (61, 53))
    def bottom(w, kind):
        b = body(P, w, 38, 194, 232); d = ImageDraw.Draw(b)
        d.line([(0, 0), (w, 0)], fill=C(P['hi'])); d.line([(0, 37), (w, 37)], fill=C(P['lo']))
        if kind == 'l':
            d.line([(0, 0), (0, 37)], fill=C(P['hi']))
            for x, lab in ((14, 'ADD'), (43, 'REM'), (72, 'SEL'), (101, 'MISC')):
                bt = button(P, 22, 18); ptext(bt, (22 - twidth(lab)) // 2, 7, lab, P['btn_fg']); b.paste(bt, (x, 8))
        if kind == 'r':
            d.line([(w - 1, 0), (w - 1, 37)], fill=C(P['lo']))
            recess(b, (5, 8, 98, 17), P, P['lcd_bg'])
            for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next', 'eject']):
                ic = Image.new('RGB', (8, 9), C(P['lcd_bg'])); x = 2 + [0, 8, 18, 26, 34, 43][i]
                mini = Image.new('RGB', (16, 16), C(P['lcd_bg'])); icon(mini, k, 8, 8, P['lcd_fg']); ic = mini.resize((8, 8), Image.NEAREST)
                b.paste(ic, (x, 22))
            recess(b, (65, 21, 92, 30), P, P['lcd_bg'])
            bt = button(P, 22, 18); ptext(bt, (22 - twidth('LIST')) // 2, 7, 'LIST', P['btn_fg']); b.paste(bt, (106, 8))
        return b
    img.paste(bottom(125, 'l'), (0, 72)); img.paste(bottom(150, 'r'), (126, 72)); img.paste(bottom(25, 'm'), (179, 0))
    return img

def build(P, out):
    tb = make_titlebar(P)
    files = {
        'main.bmp': make_main(P), 'titlebar.bmp': tb, 'cbuttons.bmp': make_cbuttons(P), 'numbers.bmp': make_numbers(P),
        'text.bmp': make_text(P), 'playpaus.bmp': make_playpaus(P), 'monoster.bmp': make_monoster(P), 'posbar.bmp': make_posbar(P),
        'volume.bmp': make_volume(P), 'balance.bmp': make_volume(P, True), 'shufrep.bmp': make_shufrep(P),
        'eqmain.bmp': make_eqmain(P, tb), 'pledit.bmp': make_pledit(P, tb),
    }
    vis = P['vis']; osc = P.get('osc', [P['lcd_fg']] * 5)
    cols = [P['lcd_bg'], P['lcd_dim']] + vis + osc + [P.get('peak', '#ffffff')]
    viscolor = '\r\n'.join('%d,%d,%d, // %d' % (*C(c), i) for i, c in enumerate(cols)) + '\r\n'
    pl = P['pl']
    pledit = '[Text]\r\nNormal=%s\r\nCurrent=%s\r\nNormalBG=%s\r\nSelectedBG=%s\r\nFont=%s\r\n' % (pl['normal'], pl['current'], pl['bg'], pl['sel'], pl.get('font', 'Arial'))
    readme = '%s\r\nAn original skin in a 2000s style, made for LMPlayer.\r\nFree to use, share and remix.\r\n' % P['name']
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, im in files.items(): z.writestr(n, save_bmp(im))
        z.writestr('viscolor.txt', viscolor); z.writestr('pledit.txt', pledit); z.writestr('readme.txt', readme)
    return files

def ramp(*stops, n=16):
    out = []
    for i in range(n):
        t = i / (n - 1) * (len(stops) - 1); k = min(int(t), len(stops) - 2)
        out.append('#%02x%02x%02x' % mix(stops[k], stops[k + 1], t - k))
    return out

FIRE = ramp('#ef3110', '#e6c000', '#18a018')
SKINS = [
 dict(name='Retro Classic', body='plain', frame=('#3d3d52', '#23232f'), hi='#6c6c8a', lo='#101016', title_style='ribbed', title=('#d8c58a', '#6f5f34'), title_fg='#efe6c0', label='#c9cbe0',
      lcd_bg='#000000', lcd_fg='#22e622', lcd_dim='#0c2a0c', btn=('#bcbcd0', '#6e6e86'), btn_fg='#14141c', btn_edge='#0c0c12', shape='bevel', acc=('#18a018', '#3ce63c'), thumb=('#ece6c6', '#a49e7c'),
      tbtn=('#d6c896', '#8a7c4c'), tbtn_fg='#1b1b10', vis=FIRE, peak='#a8a8a8', pl=dict(normal='#22e622', current='#ffffff', bg='#000000', sel='#0000c6'), tag='CLASSIC'),
 dict(name='Luna Blue', body='gloss', frame=('#3d7be6', '#1c4ab8'), hi='#9cc0ff', lo='#0a2a78', title_style='gradient', title=('#2f7af0', '#0a46c8'), title_fg='#ffffff', title_shadow='#0f1060', label='#ffffff',
      lcd_bg='#06153a', lcd_fg='#8fd4ff', lcd_dim='#132a5c', btn=('#ffffff', '#cbd8ef'), btn_fg='#1d3a7a', btn_edge='#0a2a78', shape='round', acc=('#2ec230', '#9de04a'), thumb=('#ffffff', '#c4d2ec'),
      tbtn=('#7ba7fb', '#1e4fd5'), tbtn_fg='#ffffff', vis=ramp('#e8f8a0', '#7cd84a', '#1e9e2a'), pl=dict(normal='#cfe6ff', current='#ffffff', bg='#081a44', sel='#316ac5'), tag='LUNA'),
 dict(name='Luna Olive', body='gloss', frame=('#a5b46e', '#7a8c3e'), hi='#d8e2b0', lo='#4b5a1c', title_style='gradient', title=('#b9c98a', '#7f9043'), title_fg='#ffffff', title_shadow='#3c4818', label='#fbffe8',
      lcd_bg='#1a2108', lcd_fg='#e6f2a8', lcd_dim='#2e3a12', btn=('#fbfbf0', '#d8dcc0'), btn_fg='#3c4818', btn_edge='#4b5a1c', shape='round', acc=('#93a556', '#e6f2a8'), thumb=('#ffffff', '#d8dcc0'),
      tbtn=('#d5e2a6', '#93a35a'), tbtn_fg='#ffffff', vis=ramp('#fff4b0', '#c8d870', '#6b7a2e'), pl=dict(normal='#e6f2a8', current='#ffffff', bg='#1a2108', sel='#6b7a2e'), tag='OLIVE'),
 dict(name='Aqua Gel', body='pinstripe', frame=('#f2f2f2', '#dcdcdc'), hi='#ffffff', lo='#8a8a8a', title_style='gradient', title=('#f4f4f4', '#cfcfcf'), title_fg='#2a2a2a', label='#3a3a3a',
      lcd_bg='#d8e8fb', lcd_fg='#12203a', lcd_dim='#b6cbe6', btn=('#7fb8f5', '#1d61cf'), btn_on=('#7fb8f5', '#1d61cf'), btn_fg='#ffffff', btn_edge='#0b3a8c', shape='gel', acc=('#2a74d8', '#7cc0ff'), thumb=('#d6ebff', '#2d6fd2'),
      tbtn=('#ff8c78', '#c8250e'), tbtn_fg='#7a1000', vis=ramp('#0b4fd0', '#59a9ff', '#a8d4ff'), osc=['#12203a'] * 5, peak='#0b4fd0', pl=dict(normal='#12203a', current='#1a4fb0', bg='#ffffff', sel='#a8ccf5'), tag='AQUA'),
 dict(name='Brushed Metal', body='metal', frame=('#d9d9d9', '#a6a6a6'), hi='#ffffff', lo='#5a5a5a', title_style='flat', title=('#c4c4c4', '#a8a8a8'), title_fg='#222222', label='#262626',
      lcd_bg='#e6ebce', lcd_fg='#1d1d1d', lcd_dim='#cfd5b2', btn=('#ffffff', '#a7a7a7'), btn_fg='#2b2b2b', btn_edge='#4a4a4a', shape='gel', acc=('#5b5b5b', '#3d80df'), thumb=('#ffffff', '#9a9a9a'),
      tbtn=('#ffffff', '#9a9a9a'), tbtn_fg='#333333', vis=ramp('#3d3d3d', '#6b6b6b', '#9a9a9a'), osc=['#1d1d1d'] * 5, peak='#1d1d1d', pl=dict(normal='#1d1d1d', current='#2c6fd6', bg='#f4f5ee', sel='#b9d1f5'), tag='METAL'),
 dict(name='Gloss Black', body='gloss', frame=('#2e3035', '#060607'), hi='#55585e', lo='#000000', title_style='gloss', title=('#3a3d42', '#0b0c0e'), title_fg='#cfd6df', label='#9fb6cf',
      lcd_bg='#000000', lcd_fg='#7fd0ff', lcd_dim='#0b1d2c', btn=('#4a5058', '#0d0e11'), btn_on=('#57c4ff', '#0d5fc0'), btn_fg='#e9f4ff', btn_edge='#000000', shape='gel', acc=('#1c6fd0', '#6fd0ff'), thumb=('#ffffff', '#5fb0f0'),
      tbtn=('#4a5058', '#0d0e11'), tbtn_fg='#cfd6df', vis=ramp('#bfe6ff', '#2f8de8', '#0a3c8a'), pl=dict(normal='#c9d1db', current='#5fc3ff', bg='#0a0b0c', sel='#1b4a8a'), tag='GLOSS'),
 dict(name='Digital Rain', body='scan', frame=('#021a08', '#000000'), hi='#0a5f1e', lo='#000000', title_style='flat', title=('#03270c', '#03270c'), title_fg='#00ff41', label='#00c832',
      lcd_bg='#000000', lcd_fg='#00ff41', lcd_dim='#032a0e', btn=('#032a0e', '#000000'), btn_fg='#00ff41', btn_edge='#00c832', shape='bevel', acc=('#0a5f1e', '#00ff41'), thumb=('#00ff41', '#00a02a'),
      tbtn=('#032a0e', '#000000'), tbtn_fg='#00ff41', vis=ramp('#b6ffc8', '#00ff41', '#0a5f1e'), peak='#ffffff', pl=dict(normal='#00c832', current='#b6ffc8', bg='#000000', sel='#0a5f1e'), tag='RAIN', label_txt='CODE'),
 dict(name='Candy Blueberry', body='pinstripe', frame=('#8fd4f5', '#1a9ad6'), hi='#e6f7ff', lo='#0a5a8a', title_style='gloss', title=('#ffffff', '#cfefff'), title_fg='#0a5a8a', label='#063a5a',
      lcd_bg='#e8ecdc', lcd_fg='#1c2416', lcd_dim='#cdd3bd', btn=('#bfe8ff', '#1a9ad6'), btn_fg='#ffffff', btn_edge='#0a5a8a', shape='gel', acc=('#0a5a8a', '#1a9ad6'), thumb=('#ffffff', '#8fd4f5'),
      tbtn=('#bfe8ff', '#1a9ad6'), tbtn_fg='#ffffff', vis=ramp('#8fd4f5', '#1a9ad6', '#0a5a8a'), osc=['#1c2416'] * 5, peak='#0a5a8a', pl=dict(normal='#063a5a', current='#1a9ad6', bg='#f4fbff', sel='#9fdcf8'), tag='CANDY'),
 dict(name='Candy Tangerine', body='pinstripe', frame=('#ffc27a', '#ff8a1c'), hi='#fff0dc', lo='#b0520a', title_style='gloss', title=('#ffffff', '#ffe6c8'), title_fg='#9a4500', label='#6a3000',
      lcd_bg='#e8ecdc', lcd_fg='#1c2416', lcd_dim='#cdd3bd', btn=('#ffe0b8', '#ff8a1c'), btn_fg='#ffffff', btn_edge='#b0520a', shape='gel', acc=('#b0520a', '#ff8a1c'), thumb=('#ffffff', '#ffc27a'),
      tbtn=('#ffe0b8', '#ff8a1c'), tbtn_fg='#ffffff', vis=ramp('#ffd08a', '#ff8a1c', '#b0520a'), osc=['#1c2416'] * 5, peak='#b0520a', pl=dict(normal='#5a2a00', current='#d06a00', bg='#fffaf2', sel='#ffd6a8'), tag='CANDY'),
 dict(name='Scene Queen', body='stripes', frame=('#1a1a1a', '#000000'), hi='#ff1493', lo='#000000', title_style='flat', title=('#ff1493', '#ff1493'), title_fg='#000000', label='#ff69b4', label_c='#00ffff',
      lcd_bg='#000000', lcd_fg='#ff69b4', lcd_dim='#2a0016', btn=('#1a1a1a', '#000000'), btn_on=('#ff69b4', '#ff1493'), btn_fg='#ff69b4', btn_edge='#ff1493', shape='bevel', acc=('#ff1493', '#00ffff'), thumb=('#ffffff', '#ff69b4'),
      tbtn=('#000000', '#000000'), tbtn_fg='#ff69b4', vis=ramp('#00ffff', '#ff69b4', '#ff1493'), peak='#ffffff', pl=dict(normal='#ff9ad5', current='#00ffff', bg='#000000', sel='#7a0a4a'), tag='XOXO', label_txt='RAWR'),
 dict(name='Classic Gray', body='plain', frame=('#d4d0c8', '#c8c4bc'), hi='#ffffff', lo='#404040', title_style='gradient', title=('#0a246a', '#a6caf0'), title_fg='#ffffff', label='#000000',
      lcd_bg='#000000', lcd_fg='#00ff00', lcd_dim='#002a00', btn=('#d4d0c8', '#d4d0c8'), btn_fg='#000000', btn_edge='#404040', shape='bevel', acc=('#0a246a', '#3a6ea5'), thumb=('#e4e0d8', '#c4c0b8'),
      tbtn=('#d4d0c8', '#d4d0c8'), tbtn_fg='#000000', vis=ramp('#c8ff00', '#00ff00', '#00a000'), pl=dict(normal='#000000', current='#0a246a', bg='#ffffff', sel='#a6caf0'), tag='2000'),
 dict(name='Hi-Fi VFD', body='metal', frame=('#d7dade', '#a7abb1'), hi='#ffffff', lo='#4a4d52', title_style='flat', title=('#c9ccd1', '#c9ccd1'), title_fg='#2b2d31', label='#2b2d31',
      lcd_bg='#020606', lcd_fg='#6ff7e9', lcd_dim='#0b2422', btn=('#3a3c40', '#16171a'), btn_on=('#3a3c40', '#16171a'), btn_fg='#e6e8eb', btn_edge='#000000', shape='bevel', acc=('#3fd6c8', '#ffb347'), thumb=('#f3f4f6', '#a1a5ab'),
      tbtn=('#444444', '#111111'), tbtn_fg='#e6e8eb', vis=ramp('#ffb347', '#6ff7e9', '#3fd6c8'), peak='#ffb347', pl=dict(normal='#58d8cc', current='#c9fff9', bg='#050a0a', sel='#1d4d49'), tag='HI-FI'),
 dict(name='Frutiger Sky', body='gloss', frame=('#bdeeff', '#4cc0ee'), hi='#ffffff', lo='#0a74b8', title_style='gloss', title=('#ffffff', '#9fe6ff'), title_fg='#0b6e99', label='#064760',
      lcd_bg='#f5feff', lcd_fg='#044a6b', lcd_dim='#cdeef8', btn=('#c8ff8f', '#4cc62c'), btn_fg='#ffffff', btn_edge='#1f7d12', shape='gel', acc=('#46c02a', '#bff36a'), thumb=('#ffffff', '#8fe3ff'),
      tbtn=('#c8f6ff', '#1a9bd6'), tbtn_fg='#ffffff', vis=ramp('#c8ff8f', '#2bc0f0', '#0a74b8'), osc=['#044a6b'] * 5, peak='#139b35', pl=dict(normal='#064760', current='#139b35', bg='#f2fcff', sel='#9fe6ff'), tag='AERO'),
 dict(name='Royale Noir', body='gloss', frame=('#3a3a3a', '#111111'), hi='#6b6b6b', lo='#000000', title_style='gradient', title=('#5a5a5a', '#0c0c0c'), title_fg='#ffffff', label='#cfcfcf',
      lcd_bg='#050505', lcd_fg='#79d35f', lcd_dim='#142410', btn=('#777777', '#222222'), btn_on=('#8de07a', '#2d9a2a'), btn_fg='#eaeaea', btn_edge='#000000', shape='gel', acc=('#2f8f22', '#a7f08f'), thumb=('#ffffff', '#8de07a'),
      tbtn=('#777777', '#222222'), tbtn_fg='#ffffff', vis=ramp('#e6ffd8', '#79d35f', '#2f8f22'), pl=dict(normal='#dddddd', current='#79d35f', bg='#111111', sel='#3a7d2a'), tag='NOIR'),
 dict(name='Mono LCD', body='scan', frame=('#a9c294', '#94ad7f'), hi='#c8dcb6', lo='#26302a', title_style='flat', title=('#1d2a16', '#1d2a16'), title_fg='#a9c294', label='#1d2a16',
      lcd_bg='#a2bb8d', lcd_fg='#1d2a16', lcd_dim='#91a97e', btn=('#2d3a2a', '#1d2a16'), btn_fg='#a9c294', btn_edge='#0e150b', shape='round', acc=('#1d2a16', '#1d2a16'), thumb=('#2d3a2a', '#1d2a16'),
      tbtn=('#2d3a2a', '#1d2a16'), tbtn_fg='#a9c294', vis=['#1d2a16'] * 16, osc=['#1d2a16'] * 5, peak='#1d2a16', pl=dict(normal='#1d2a16', current='#000000', bg='#a9c294', sel='#7f9a6b'), tag='3310'),
 # ----- modern -----
 dict(name='Modern Midnight', body='plain', frame=('#1f2331', '#191c28'), hi='#2b3042', lo='#2b3042', title_style='minimal', title=('#161925', '#2b3042'), title_fg='#e6e9f2', label='#8b93a7', title_text='LMPLAYER',
      lcd_bg='#12141c', lcd_fg='#5ee6d0', lcd_dim='#1a2430', btn=('#2b3042', '#3a4157'), btn_on=('#5ee6d0', '#5ee6d0'), btn_fg='#e6e9f2', btn_edge='#2b3042', shape='flat', acc=('#7c6cff', '#5ee6d0'), thumb=('#ffffff', '#d7dbe6'), thumb_style='pill',
      tbtn=('#2b3042', '#2b3042'), tbtn_fg='#c9cfdd', vis=ramp('#5ee6d0', '#7c9cff', '#7c6cff'), peak='#ffffff', pl=dict(normal='#c9cfdd', current='#5ee6d0', bg='#12141c', sel='#2b3042'), tag='MODERN'),
 dict(name='Modern Snow', body='plain', frame=('#f6f7f9', '#eef0f4'), hi='#dfe3ea', lo='#dfe3ea', title_style='minimal', title=('#ffffff', '#dfe3ea'), title_fg='#20242c', label='#6b7280', title_text='LMPLAYER',
      lcd_bg='#ffffff', lcd_fg='#2563eb', lcd_dim='#e8edf6', btn=('#e6e9ef', '#d5dae3'), btn_on=('#2563eb', '#2563eb'), btn_fg='#20242c', btn_edge='#dfe3ea', shape='flat', acc=('#2563eb', '#60a5fa'), thumb=('#2563eb', '#1d4ed8'), thumb_style='pill',
      tbtn=('#e6e9ef', '#e6e9ef'), tbtn_fg='#4b5563', vis=ramp('#93c5fd', '#3b82f6', '#1e40af'), osc=['#2563eb'] * 5, peak='#1e40af', pl=dict(normal='#20242c', current='#2563eb', bg='#ffffff', sel='#dbe7ff'), tag='MODERN'),
 dict(name='Modern Frost', body='plain', frame=('#323946', '#2b313c'), hi='#3b4252', lo='#3b4252', title_style='minimal', title=('#2b313c', '#3b4252'), title_fg='#eceff4', label='#a3adbf', title_text='LMPLAYER',
      lcd_bg='#242933', lcd_fg='#88c0d0', lcd_dim='#2e3542', btn=('#3b4252', '#4c566a'), btn_on=('#88c0d0', '#88c0d0'), btn_fg='#eceff4', btn_edge='#3b4252', shape='flat', acc=('#5e81ac', '#88c0d0'), thumb=('#eceff4', '#d8dee9'), thumb_style='pill',
      tbtn=('#3b4252', '#3b4252'), tbtn_fg='#d8dee9', vis=ramp('#8fbcbb', '#88c0d0', '#5e81ac'), peak='#eceff4', pl=dict(normal='#d8dee9', current='#88c0d0', bg='#242933', sel='#3b4252'), tag='MODERN'),
 dict(name='Modern Coral', body='plain', frame=('#2a1f26', '#231a20'), hi='#3a2c34', lo='#3a2c34', title_style='minimal', title=('#201820', '#3a2c34'), title_fg='#ffe9e0', label='#c7a9a6', title_text='LMPLAYER',
      lcd_bg='#1b1418', lcd_fg='#ff8a6b', lcd_dim='#2c1f24', btn=('#3a2c34', '#4a3842'), btn_on=('#ff8a6b', '#ff8a6b'), btn_fg='#ffe9e0', btn_edge='#3a2c34', shape='flat', acc=('#ff5e7e', '#ffb86b'), thumb=('#ffffff', '#ffd9cc'), thumb_style='pill',
      tbtn=('#3a2c34', '#3a2c34'), tbtn_fg='#ffd9cc', vis=ramp('#ffd36b', '#ff8a6b', '#ff3d7f'), peak='#ffffff', pl=dict(normal='#f2d6cf', current='#ff8a6b', bg='#1b1418', sel='#4a3842'), tag='MODERN'),
 # ----- cyberpunk -----
 dict(name='Neon City', body='grid', frame=('#0c1028', '#05060f'), grid='#14204a', hi='#00f0ff', lo='#ff2bd6', title_style='glitch', title=('#070918', '#ff2bd6'), title_fg='#ffffff', label='#7fe9ff', label_c='#ff6be6', title_text='LMPLAYER',
      lcd_bg='#03040c', lcd_fg='#00f0ff', lcd_dim='#0a1a2e', btn=('#18224a', '#0a0e24'), btn_on=('#ff2bd6', '#8a0a6e'), btn_fg='#00f0ff', btn_edge='#ff2bd6', shape='cut', acc=('#ff2bd6', '#00f0ff'), thumb=('#00f0ff', '#007a8a'),
      tbtn=('#0a0e24', '#0a0e24'), tbtn_fg='#ff2bd6', vis=ramp('#00f0ff', '#8a5cff', '#ff2bd6'), osc=['#00f0ff', '#00f0ff', '#8a5cff', '#ff2bd6', '#ff2bd6'], peak='#ffffff', pl=dict(normal='#7fe9ff', current='#ff6be6', bg='#03040c', sel='#3a0a5e'), tag='2077'),
 dict(name='Night Market', body='hazard', frame=('#f3e600', '#d9cc00'), hazard='#111111', hi='#fff9a8', lo='#111111', title_style='glitch', title=('#111111', '#02d7f2'), title_fg='#f3e600', glitch_a='#02d7f2', glitch_b='#ff003c', label='#111111', title_text='NIGHT MARKET',
      lcd_bg='#0b0b0b', lcd_fg='#02d7f2', lcd_dim='#0a2328', btn=('#1a1a1a', '#0b0b0b'), btn_on=('#02d7f2', '#028a9a'), btn_fg='#f3e600', btn_edge='#02d7f2', shape='cut', acc=('#ff003c', '#02d7f2'), thumb=('#111111', '#333333'),
      tbtn=('#111111', '#111111'), tbtn_fg='#f3e600', vis=ramp('#ff003c', '#f3e600', '#02d7f2'), peak='#ffffff', pl=dict(normal='#f3e600', current='#02d7f2', bg='#0b0b0b', sel='#5a0016'), tag='SECTOR 7'),
 dict(name='Synth Grid', body='grid', frame=('#2a0a4a', '#12002a'), grid='#4a1a7a', hi='#ff71ce', lo='#01cdfe', title_style='glitch', title=('#1a0036', '#b967ff'), title_fg='#fffb96', glitch_a='#01cdfe', glitch_b='#ff71ce', label='#ff71ce', label_c='#01cdfe', title_text='SYNTH GRID',
      lcd_bg='#0d001f', lcd_fg='#ff71ce', lcd_dim='#2a0a40', btn=('#3a0a6a', '#1a0036'), btn_on=('#01cdfe', '#0a6a8a'), btn_fg='#fffb96', btn_edge='#b967ff', shape='cut', acc=('#b967ff', '#01cdfe'), thumb=('#fffb96', '#ff71ce'),
      tbtn=('#1a0036', '#1a0036'), tbtn_fg='#ff71ce', vis=ramp('#fffb96', '#ff71ce', '#b967ff', '#01cdfe'), peak='#fffb96', pl=dict(normal='#ffb3e6', current='#01cdfe', bg='#0d001f', sel='#5a1a8a'), tag='1986/2086'),
 dict(name='Red Ronin', body='scan', frame=('#141414', '#060606'), hi='#ff003c', lo='#000000', title_style='glitch', title=('#0a0a0a', '#ff003c'), title_fg='#ffffff', glitch_a='#ff003c', glitch_b='#7a0018', label='#ff4d6d', label_c='#ffffff', title_text='RED RONIN',
      lcd_bg='#000000', lcd_fg='#ff2a4f', lcd_dim='#2a0008', btn=('#1e1e1e', '#0a0a0a'), btn_on=('#ff003c', '#7a0018'), btn_fg='#ffffff', btn_edge='#ff003c', shape='cut', acc=('#7a0018', '#ff003c'), thumb=('#ffffff', '#ff4d6d'),
      tbtn=('#0a0a0a', '#0a0a0a'), tbtn_fg='#ff003c', vis=ramp('#ffffff', '#ff4d6d', '#7a0018'), peak='#ffffff', pl=dict(normal='#e6e6e6', current='#ff2a4f', bg='#000000', sel='#5a0016'), tag='RONIN'),
]

# ----- more 2000s themes, from the first (web) version of the player -----
def hexs(c): c = C(c); return '#%02x%02x%02x' % c
def candy(name, c, d, l):
    return dict(name=name, body='pinstripe', frame=(l, c), hi=hexs(lighten(l, .8)), lo=d, title_style='gloss', title=('#ffffff', hexs(lighten(l, .7))), title_fg=d, label=hexs(darken(d, .35)),
                lcd_bg='#e8ecdc', lcd_fg='#1c2416', lcd_dim='#cdd3bd', btn=(hexs(lighten(l, .5)), c), btn_fg='#ffffff', btn_edge=d, shape='gel', acc=(d, c), thumb=('#ffffff', l),
                tbtn=(hexs(lighten(l, .5)), c), tbtn_fg='#ffffff', vis=ramp(l, c, d), osc=['#1c2416'] * 5, peak=d,
                pl=dict(normal=hexs(darken(d, .35)), current=c, bg=hexs(lighten(l, .9)), sel=hexs(lighten(l, .35))), tag='CANDY')
RAINBOW = ['#ff0000', '#ff8000', '#ffff00', '#00ff00', '#00ffff', '#0000ff', '#ff00ff']
SKINS += [
 candy('Candy Lime', '#74c21a', '#3f7a0a', '#c2ec7c'),
 candy('Candy Grape', '#8a4cc4', '#4e2180', '#c9a3ef'),
 candy('Candy Strawberry', '#e8456f', '#9a1c40', '#ffa3bb'),
 dict(name='Homepage 2000', body='stars', frame=('#000033', '#00001c'), hi='#e0e0e0', lo='#404040', title_style='hgrad', title_hstops=RAINBOW, title=('#ff00ff', '#7a007a'), title_fg='#ffffff', title_shadow='#000000',
      title_text='WELCOME TO LMPLAYER', label='#ffff00', lcd_bg='#000080', lcd_fg='#00ff00', lcd_dim='#0c1c78', btn=('#d4d4d4', '#b4b4b4'), btn_on=('#ff9cff', '#ff00ff'), btn_fg='#000000', btn_edge='#404040',
      shape='bevel', acc=('#ff00ff', '#00ffff'), thumb=('#e8e8e8', '#a8a8a8'), tbtn=('#d4d4d4', '#b4b4b4'), tbtn_fg='#000000', vis=ramp('#ff0000', '#ffff00', '#00ff00', '#00ffff', '#ff00ff'), peak='#ffffff',
      pl=dict(normal='#ffff00', current='#00ffff', bg='#000033', sel='#800080'), tag='UNDER CONSTRUCTION'),
 dict(name='Y2K Chrome', body='chrome', frame=('#fdfdff', '#a7abb7'), frame_stops=[(0, '#fdfdff'), (.16, '#c7cbd6'), (.30, '#f3f4f8'), (.49, '#8d929e'), (.51, '#c9ccd6'), (.80, '#fafafa'), (1, '#a7abb7')],
      hi='#ffffff', lo='#6d7282', title_style='gloss', title=('#f4f5fa', '#b8bdcb'), title_fg='#1b1e28', title_shadow='#ffffff', label='#2a2e3a', lcd_bg='#0b1630', lcd_fg='#9ff4ff', lcd_dim='#16294a',
      btn=('#ffffff', '#9aa1b3'), btn_on=('#f0c8ff', '#b23fe0'), btn_fg='#2a2e3a', btn_edge='#4d5363', shape='gel', acc=('#55e6ff', '#b23fe0'), thumb=('#ffffff', '#9aa1b3'), tbtn=('#ffffff', '#9aa1b3'), tbtn_fg='#3d4250',
      vis=ramp('#ff8bf0', '#a07bff', '#55e6ff'), peak='#ffffff', pl=dict(normal='#14161c', current='#b23fe0', bg='#f3f4f8', sel='#d9d1ff'), tag='Y2K'),
 dict(name='Luna Silver', body='gloss', frame=('#d9d9e4', '#a9aabd'), hi='#f4f4f8', lo='#7b7b8f', title_style='gradient', title=('#f0f0f6', '#b9bacb'), title_fg='#000000', title_shadow='#ffffff', label='#1e1e2e',
      lcd_bg='#0c2050', lcd_fg='#d6ebff', lcd_dim='#1a3266', btn=('#ffffff', '#c8c9d8'), btn_fg='#33335a', btn_edge='#7b7b8f', shape='round', acc=('#8e90b0', '#3ec13b'), thumb=('#ffffff', '#c8c9d8'),
      tbtn=('#ffffff', '#b9bacb'), tbtn_fg='#333333', vis=ramp('#e6e7f2', '#9a9cc0', '#5b5d80'), peak='#ffffff', pl=dict(normal='#000000', current='#33335a', bg='#ffffff', sel='#b9bad6'), tag='SILVER'),
 dict(name='Neon Trance', body='plain', frame=('#141a2e', '#070a14'), hi='#00e5ff', lo='#a000ff', title_style='hgrad', title_hstops=['#00606e', '#4a0078'], title=('#00606e', '#4a0078'), title_fg='#e8fbff',
      label='#7fefff', label_c='#bf7fff', lcd_bg='#060914', lcd_fg='#00e5ff', lcd_dim='#0b1a2e', btn=('#1b2440', '#0a0f1f'), btn_on=('#7a00c0', '#3a0060'), btn_fg='#00e5ff', btn_edge='#00e5ff', shape='cut',
      acc=('#a000ff', '#00e5ff'), thumb=('#00e5ff', '#006a7a'), tbtn=('#0a0f1f', '#0a0f1f'), tbtn_fg='#00e5ff', vis=ramp('#ff00e5', '#7a5cff', '#00e5ff'), peak='#ffffff',
      pl=dict(normal='#bfefff', current='#00e5ff', bg='#060914', sel='#3a1060'), tag='TRANCE'),
 dict(name='Click Wheel', body='gloss', frame=('#ffffff', '#dfe2e6'), hi='#ffffff', lo='#c5c9cf', title_style='minimal', title=('#f7f8fa', '#dfe2e6'), title_fg='#8a9099', label='#8a9099',
      lcd_bg='#dce8f3', lcd_fg='#111418', lcd_dim='#c6d5e3', btn=('#f4f5f7', '#e9ebee'), btn_on=('#4a4f56', '#2b2f34'), btn_fg='#7d838c', btn_edge='#cfd3d8', shape='pill', acc=('#3b78cc', '#4f8ad9'),
      thumb=('#ffffff', '#cdd2d8'), thumb_style='pill', tbtn=('#f4f5f7', '#f4f5f7'), tbtn_fg='#9aa0a8', vis=ramp('#9fb9d3', '#5b7da0', '#33475b'), osc=['#33475b'] * 5, peak='#33475b',
      pl=dict(normal='#1a1a1a', current='#3b78cc', bg='#ffffff', sel='#d6e4f7'), tag='CLICK'),
 dict(name='Royale', body='gloss', frame=('#f3f6fc', '#d4dff2'), hi='#ffffff', lo='#0f2a78', title_style='gloss', title=('#3368d6', '#1a43a8'), title_fg='#ffffff', title_shadow='#0f2a78', label='#12306e',
      lcd_bg='#0c1d4a', lcd_fg='#e8f4ff', lcd_dim='#1e3d86', btn=('#ffffff', '#9db6e8'), btn_on=('#8de07a', '#2d9a2a'), btn_fg='#12306e', btn_edge='#0f2a78', shape='gel', acc=('#2d9a2a', '#a7f08f'),
      thumb=('#ffffff', '#3d6fd0'), tbtn=('#8fb3ff', '#2f61d6'), tbtn_fg='#ffffff', vis=ramp('#a7f08f', '#59a2ff', '#1f4fbd'), peak='#ffffff',
      pl=dict(normal='#000000', current='#1f4fbd', bg='#ffffff', sel='#b9cff5'), tag='ROYALE'),
 dict(name='Web 2.0 Beta', body='stripes', stripe_dark=True, frame=('#ffffff', '#eef3e6'), hi='#ffffff', lo='#cfd6c6', title_style='gloss', title=('#b4ea6e', '#69b514'), title_fg='#ffffff', title_shadow='#3c6a08',
      label='#555555', lcd_bg='#f7f7f5', lcd_fg='#333333', lcd_dim='#e6e8e2', btn=('#ffffff', '#e3e6de'), btn_on=('#ffb04a', '#ff7b00'), btn_fg='#555555', btn_edge='#c9ccc4', shape='gel',
      acc=('#ff7b00', '#69b514'), thumb=('#ffb04a', '#ff7b00'), thumb_style='pill', tbtn=('#d8f5b0', '#8fd43a'), tbtn_fg='#ffffff', vis=ramp('#ff3d7f', '#ff9a2a', '#69b514'), osc=['#69b514'] * 5, peak='#ff7b00',
      pl=dict(normal='#333333', current='#ff7b00', bg='#ffffff', sel='#dff3c4'), tag='BETA'),
 dict(name='Human Brown', body='plain', frame=('#efebe7', '#ddd5cc'), hi='#ffffff', lo='#5a432f', title_style='gradient', title=('#b08a62', '#7b5c3c'), title_fg='#ffffff', title_shadow='#3b2412', label='#4a3826',
      lcd_bg='#fdfbf8', lcd_fg='#2a2118', lcd_dim='#ebe4dc', btn=('#faf8f5', '#e0d8cf'), btn_on=('#f9b26a', '#d96d17'), btn_fg='#4a3826', btn_edge='#a8957f', shape='round', acc=('#e07a1f', '#d96d17'),
      thumb=('#f9b26a', '#d0650c'), tbtn=('#c9a985', '#8f6e4c'), tbtn_fg='#ffffff', vis=ramp('#ffd08a', '#e07a1f', '#7a4a1a'), osc=['#7a4a1a'] * 5, peak='#7a4a1a',
      pl=dict(normal='#1f1a15', current='#d96d17', bg='#ffffff', sel='#f3c9a0'), tag='HUMAN'),
 dict(name='Cross Wave', body='plain', deco='waves', frame=('#b0302a', '#5a1210'), hi='#d86a64', lo='#3a0806', title_style='minimal', title=('#a52a24', '#c8504a'), title_fg='#ffffff', label='#ffe0e0',
      lcd_bg='#3a0a08', lcd_fg='#ffffff', lcd_dim='#5a1a16', btn=('#c0443e', '#9a2a24'), btn_on=('#ea7a74', '#c8504a'), btn_fg='#ffffff', btn_edge='#e08a84', shape='flat', acc=('#ffffff', '#ffd0d0'),
      thumb=('#ffffff', '#ffd6d4'), thumb_style='pill', tbtn=('#a52a24', '#a52a24'), tbtn_fg='#ffffff', vis=ramp('#ffffff', '#ffd0d0', '#ff8a84'), osc=['#ffffff'] * 5, peak='#ffffff',
      pl=dict(normal='#ffe6e4', current='#ffffff', bg='#4a0e0c', sel='#8a2a24'), tag='WAVE'),
 dict(name='Aero Glass', body='gloss', deco='aurora', aurora=[(60, 100, 95, '#3cc878', .55), (230, 12, 105, '#2878ff', .55)], frame=('#27323f', '#05080c'), hi='#8fb3d8', lo='#000000',
      title_style='gloss', title=('#bcd3ee', '#6f8fbd'), title_fg='#0c1220', title_shadow='#e6f0ff', label='#cfe3ff', lcd_bg='#03060c', lcd_fg='#8fd8ff', lcd_dim='#0c1a2a',
      btn=('#4a5868', '#0d141c'), btn_on=('#7fd0ff', '#1b5fd0'), btn_fg='#eaf3ff', btn_edge='#000000', shape='gel', acc=('#1b5fd0', '#46c2ff'), thumb=('#ffffff', '#46c2ff'),
      tbtn=('#bcd3ee', '#6f8fbd'), tbtn_fg='#0c1220', vis=ramp('#e6f7ff', '#46c2ff', '#1b5fd0'), peak='#ffffff', pl=dict(normal='#dfeaff', current='#7fd0ff', bg='#070c14', sel='#1b4a8a'), tag='GLASS'),
 dict(name='Ribbon Blue', body='gloss', frame=('#e4edf8', '#c9dbf2'), hi='#ffffff', lo='#8db2e3', title_style='gloss', title=('#e4ecf7', '#bfd2ed'), title_fg='#3e6aaa', label='#15428b',
      lcd_bg='#ffffff', lcd_fg='#15428b', lcd_dim='#e3ecf8', btn=('#ffffff', '#d3e2f6'), btn_on=('#ffe48a', '#ffc23a'), btn_fg='#15428b', btn_edge='#a7c3e8', shape='round', acc=('#ffb000', '#ffd24a'),
      thumb=('#fff9da', '#ffd24a'), tbtn=('#e4ecf7', '#bfd2ed'), tbtn_fg='#4b74b5', vis=ramp('#ffd24a', '#4f8ad9', '#15428b'), osc=['#15428b'] * 5, peak='#15428b',
      pl=dict(normal='#15428b', current='#c07800', bg='#ffffff', sel='#ffe9a0'), tag='RIBBON'),
 dict(name='Lowercase', body='plain', deco='swoosh', lower=True, frame=('#161616', '#0d0d0d'), hi='#2a2a2a', lo='#000000', title_style='minimal', title=('#111111', '#ec008c'), title_fg='#ffffff', label='#999999',
      lcd_bg='#0d0d0d', lcd_fg='#ffffff', lcd_dim='#222222', btn=('#141414', '#141414'), btn_on=('#ff6a00', '#ec008c'), btn_fg='#ffffff', btn_edge='#ffffff', shape='outline', acc=('#ff6a00', '#ec008c'),
      thumb=('#ffffff', '#dddddd'), thumb_style='pill', tbtn=('#111111', '#111111'), tbtn_fg='#777777', vis=ramp('#ffffff', '#ec008c', '#ff6a00'), peak='#ffffff',
      pl=dict(normal='#aaaaaa', current='#ec008c', bg='#0d0d0d', sel='#2a2a2a'), tag='LOWERCASE'),
]
# drawn entirely at high resolution by gen_modern.py (neon, aero) and gen_car.py (car stereo faceplates)
for _n, _b, _h, _cat in (('Blue Neon', 'blueneon', 214, 'Modern'), ('Pink Neon', 'neon', 318, 'Modern'), ('Green Neon', 'neon', 138, 'Modern'), ('Red Neon', 'neon', 356, 'Modern'),
                         ('Aero Sky', 'aero', 208, '2000s classics'), ('Aero Leaf', 'aero', 128, '2000s classics'), ('Aero Blush', 'aero', 330, '2000s classics'),
                         ('Car Stereo Blue', 'car', 205, 'Car stereo'), ('Car Stereo Green', 'car', 122, 'Car stereo'), ('Car Stereo Red', 'car', 0, 'Car stereo'), ('Car Stereo Amber', 'car', 36, 'Car stereo')):
    SKINS.append(dict(name=_n, builder=_b, hue=_h, cat=_cat))
# menu order: the 2000s in roughly the order they appeared, then modern, then cyberpunk
ORDER = ['Retro Classic', 'Candy Blueberry', 'Candy Tangerine', 'Candy Lime', 'Candy Grape', 'Candy Strawberry', 'Digital Rain', 'Homepage 2000', 'Classic Gray', 'Y2K Chrome',
         'Aqua Gel', 'Luna Blue', 'Luna Olive', 'Luna Silver', 'Neon Trance', 'Mono LCD', 'Hi-Fi VFD', 'Brushed Metal', 'Click Wheel', 'Royale', 'Royale Noir',
         'Scene Queen', 'Web 2.0 Beta', 'Human Brown', 'Cross Wave', 'Gloss Black', 'Aero Glass', 'Ribbon Blue', 'Frutiger Sky', 'Lowercase',
         'Aero Sky', 'Aero Leaf', 'Aero Blush',
         'Modern Midnight', 'Modern Snow', 'Modern Frost', 'Modern Coral', 'Blue Neon', 'Pink Neon', 'Green Neon', 'Red Neon',
         'Car Stereo Blue', 'Car Stereo Green', 'Car Stereo Red', 'Car Stereo Amber',
         'Neon City', 'Night Market', 'Synth Grid', 'Red Ronin']
_by = {P['name']: P for P in SKINS}
assert sorted(ORDER) == sorted(_by), set(_by) ^ set(ORDER)
SKINS = [_by[n] for n in ORDER]
for P in SKINS: P.setdefault('cat', 'Modern' if P['name'].startswith('Modern') else 'Cyberpunk' if P['name'] in ('Neon City', 'Night Market', 'Synth Grid', 'Red Ronin') else '2000s classics')

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'skins'
    os.makedirs(out, exist_ok=True)
    for P in SKINS:
        P.setdefault('label', '#ffffff')
        if P.get('builder'): import gen_modern; gen_modern.build(P, os.path.join(out, P['name'] + '.wsz'))
        else: build(P, os.path.join(out, P['name'] + '.wsz'))
        print('made', P['name'])
