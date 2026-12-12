#!/usr/bin/env python3
"""Car-stereo faceplate skins: chrome bezel, black panel, backlit rubber keys, a dot-matrix display and an
animation that the player shows in the display while music plays (anim.bmp / anim@4x.png / anim.txt).

Positive displays (blue, green) are lit LCDs with dark dots; negative ones (red, amber) glow on black.
Each colour has its own animation: city drive, ocean, race, orbit.
"""
import math, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from PIL import Image, ImageDraw
import gen_skins as G1
import gen_hd as GH
import gen_modern as GM
from gen_modern import hsv, text, rpath, Style, ADD
from gen_skins import ramp, mix, C
from gen_hd import Cv, rgb, K

ANIMS = {205: 'city', 122: 'ocean', 0: 'race', 36: 'orbit'}
FRAMES, FPS, COLS = 32, 10, 4


def palette(name, h, cat):
    positive = h in (205, 122)
    if positive:
        bg, fg, dim = (hsv(h - 8, .48, 1.0), hsv(h + 15, .92, .30), hsv(h - 6, .56, .93)) if h == 205 else (hsv(h - 20, .42, .96), hsv(h + 8, .9, .24), hsv(h - 18, .5, .89))
    else:
        bg, fg, dim = hsv(h, .75, .07), hsv(h + 4, .82, 1.0), hsv(h, .8, .19)
    il = hsv(h, .78, 1.0)
    return dict(name=name, builder='car', hue=h, cat=cat, positive=positive, illum=il,
                lcd_bg=bg, lcd_fg=fg, lcd_dim=dim, label='#c9d0d8', title_fg='#e6eaee', btn_fg=il,
                btn_on=(hsv(h, .85, .55), hsv(h, .7, 1.0)), acc=(hsv(h + 8, .9, .85), hsv(h - 8, .6, 1.0)),
                vis=ramp(hsv(h - 10, .25, 1), il, hsv(h + 10, .95, .7)) if not positive else ramp(hsv(h + 15, .95, .25), hsv(h + 10, .9, .45), hsv(h, .8, .6)),
                osc=[fg] * 5, peak=fg, frame=('#16181c', '#000000'),
                pl=dict(normal=hsv(h, .45, .95), current='#ffffff', bg='#050607', sel=hsv(h, .85, .38)))


# ---------- dot-matrix rendering ----------
def dots(img, pil, x0=0, y0=0, P=None, lit_rgb=None):
    """Draws a 1x picture as LCD dots: lit pixels (not the background colour) in the lit colour, the rest as faint dots."""
    P = P; im = pil.convert('RGB'); W, H = im.size; bg = C(P['lcd_bg']); px = im.load(); c = img.c
    img.frect(x0, y0, W, H, P['lcd_bg'])
    lit, unlit = [], []
    for y in range(H):
        for x in range(W):
            (unlit if px[x, y] == bg else lit).append((x, y, px[x, y]))
    for x, y, _ in unlit: c.rectangle(x0 + x + .1, y0 + y + .1, .8, .8)
    img.src(P['lcd_dim']); c.fill()
    if not P['positive']:  # glowing dots bleed a little light
        c.save(); c.set_operator(ADD)
        for x, y, col in lit: c.rectangle(x0 + x - .15, y0 + y - .15, 1.3, 1.3)
        img.src(P['lcd_fg'], .18); c.fill(); c.restore()
    for x, y, col in lit:
        c.rectangle(x0 + x + .08, y0 + y + .08, .84, .84); c.set_source_rgb(*[v / 255 for v in col]); c.fill()

def dot_grid(img, x, y, w, h, P):
    """Unlit dots over a whole display area (aligned to whole skin pixels)."""
    c = img.c; img.frect(x, y, w, h, P['lcd_bg'])
    for yy in range(int(y), int(y + h)):
        for xx in range(int(x), int(x + w)): c.rectangle(xx + .1, yy + .1, .8, .8)
    img.src(P['lcd_dim']); c.fill()


# ---------- animations (1x pixel art, 76x16 per frame; 1 = lit) ----------
def anim_city(i):
    im = Image.new('1', (76, 16)); d = ImageDraw.Draw(im); rnd = random.Random(4)
    far = []; x = 0
    while x < 38: w = rnd.randint(3, 6); far.append((x, w, rnd.randint(5, 9))); x += w + 1
    near = []; x = 0
    while x < 76: w = rnd.randint(5, 9); near.append((x, w, rnd.randint(7, 12), rnd.random())); x += w + rnd.randint(1, 3)
    for sx, sy in ((5, 1), (19, 3), (33, 0), (48, 2), (61, 1), (70, 4)):
        if (i // 4 + sx) % 7: d.point((sx, sy), 1)
    d.ellipse((63, 0, 67, 4), fill=1); d.ellipse((64, 0, 68, 3), fill=0)  # crescent moon
    fo = (i * 38 // FRAMES) % 38  # far layer: one period per loop
    for k in (0, 1, 2):
        for bx, w, h in far:
            x0 = bx + k * 38 - fo
            for yy in range(13 - h, 13):
                for xx in range(x0, x0 + w):
                    if 0 <= xx < 76 and (xx + yy) % 2 == 0: d.point((xx, yy), 1)
    no = (i * 76 // FRAMES) % 76  # near layer: two pixels a frame
    for k in (0, 1):
        for bx, w, h, r in near:
            x0 = bx + k * 76 - no; d.rectangle((x0, 13 - h, x0 + w - 1, 12), fill=1)
            for yy in range(14 - h, 12, 2):
                for xx in range(x0 + 1, x0 + w - 1, 2):
                    if (xx * 7 + yy * 3 + int(r * 10)) % 5: d.point((xx, yy), 0)
    d.line((0, 13, 75, 13), fill=1); d.line((0, 15, 75, 15), fill=1)
    for k in range(-1, 6):
        x0 = k * 16 - (i * 16 * 2 // FRAMES) % 16; d.line((x0, 14, x0 + 6, 14), fill=1)
    return im

def anim_ocean(i):
    im = Image.new('1', (76, 16)); d = ImageDraw.Draw(im); t = i / FRAMES
    d.arc((52, 3, 64, 15), 180, 360, fill=1); d.arc((54, 5, 62, 13), 180, 360, fill=1)  # setting sun with rays
    for ang in (200, 230, 270, 310, 340):
        r0, r1 = 7.5, 10; a = math.radians(ang)
        d.line((58 + r0 * math.cos(a), 9 + r0 * math.sin(a), 58 + r1 * math.cos(a), 9 + r1 * math.sin(a)), fill=1)
    for x in range(76):
        y1 = 10 + 1.3 * math.sin(2 * math.pi * (x / 38 - t * 2)); y2 = 12.5 + 1.0 * math.sin(2 * math.pi * (x / 19 + t * 4) + 1)
        for y in range(int(round(y1)), 16):
            if y >= round(y2) or (x + y) % 2 == 0 or y == int(round(y1)): d.point((x, y), 1)
        d.point((x, int(round(y1))), 1)
    # a dolphin leaps once a loop
    p = (t * 1.6) % 1.6
    if p < 1:
        cx = 8 + p * 34; cy = 9 - 7 * math.sin(math.pi * p); ang = math.atan2(-7 * math.pi * math.cos(math.pi * p), 34)
        for k in range(-4, 5):
            xx = int(round(cx + k * math.cos(ang))); yy = int(round(cy + k * math.sin(ang)))
            for w in (0, 1) if abs(k) < 3 else (0,):
                if 0 <= xx < 76 and 0 <= yy + w < 16: d.point((xx, yy + w), 0 if yy + w >= 10 else 1)
        fx, fy = int(round(cx + 1.5 * math.cos(ang) - 1.5 * math.sin(ang))), int(round(cy - 2))
        if 0 <= fx < 76 and 0 <= fy < 16: d.point((fx, fy), 1)
    gx = int(10 + 60 * t) % 76; d.point((gx, 2), 1); d.point((gx - 1, 1), 1); d.point((gx + 1, 1), 1)  # a gull
    return im

def anim_race(i):
    im = Image.new('1', (76, 16)); d = ImageDraw.Draw(im); t = i / FRAMES; hy = 4
    sway = int(round(3 * math.sin(2 * math.pi * t)))
    d.line((0, hy, 75, hy), fill=1)
    for k, (x, h) in enumerate(((3, 2), (9, 3), (14, 1), (58, 2), (63, 3), (70, 1))): d.line((x, hy - h, x, hy), fill=1); d.line((x - 1, hy - 1, x + 1, hy - 1), fill=1)
    vx = 38 - sway // 2
    for y in range(hy + 1, 16):
        f = (y - hy) / (16 - hy); half = 3 + f * 36
        d.point((int(vx - half), y), 1); d.point((int(vx + half), y), 1)
        z = 1 / f; stripe = int(z * 3 - t * 12) % 2
        if stripe: d.point((int(vx - half - 1), y), 1); d.point((int(vx + half + 1), y), 1)
        if int(z * 2 - t * 8) % 2 == 0: d.point((int(vx), y), 1)
    cx = 38 + sway  # the car, from behind
    d.rectangle((cx - 7, 11, cx + 7, 14), fill=1); d.rectangle((cx - 4, 9, cx + 4, 11), fill=1); d.rectangle((cx - 9, 8, cx + 9, 8), fill=1)
    d.rectangle((cx - 3, 10, cx + 3, 10), fill=0); d.point((cx - 6, 12), 0); d.point((cx + 6, 12), 0)
    d.rectangle((cx - 8, 14, cx - 5, 15), fill=1); d.rectangle((cx + 5, 14, cx + 8, 15), fill=1)
    if i % 2: d.point((cx - 2, 15), 1); d.point((cx + 2, 15), 1)  # exhaust flicker
    return im

def anim_orbit(i):
    im = Image.new('1', (76, 16)); d = ImageDraw.Draw(im); t = i / FRAMES; cx, cy, r = 38, 8, 6.6
    rnd = random.Random(9)
    for k in range(14):
        x, y = rnd.randrange(76), rnd.randrange(16)
        if abs(x - cx) > 9 and (i + k * 3) % 8: d.point((x, y), 1)
    for y in range(16):
        for x in range(76):
            dx, dy = (x - cx) / r, (y - cy) / r; q = dx * dx + dy * dy
            if q > 1: continue
            if q > .78: d.point((x, y), 1); continue
            lon = math.asin(max(-1, min(1, dx / math.sqrt(max(1e-6, 1 - dy * dy))))) + t * 2 * math.pi
            if abs(math.sin(lon * 2)) < .22 or abs(dy) < .08 or abs(abs(dy) - .55) < .07: d.point((x, y), 1)
    a = t * 2 * math.pi  # the ring and its satellite
    for k in range(120):
        u = k / 120 * 2 * math.pi; x = cx + 15 * math.cos(u); y = cy + 4 * math.sin(u) - 1.5 * math.cos(u)
        if math.sin(u) < 0 and (x - cx) ** 2 / r ** 2 + (y - cy) ** 2 / r ** 2 < 1: continue
        d.point((int(round(x)), int(round(y))), 1)
    sx, sy = cx + 15 * math.cos(a), cy + 4 * math.sin(a) - 1.5 * math.cos(a)
    if not (math.sin(a) < 0 and (sx - cx) ** 2 + (sy - cy) ** 2 < r * r): d.rectangle((int(sx) - 1, int(sy) - 1, int(sx) + 1, int(sy) + 1), fill=1)
    return im

def anim_sheet(kind, P):
    f = {'city': anim_city, 'ocean': anim_ocean, 'race': anim_race, 'orbit': anim_orbit}[kind]
    rows = (FRAMES + COLS - 1) // COLS; sheet = Image.new('RGB', (76 * COLS, 16 * rows), C(P['lcd_bg']))
    for i in range(FRAMES):
        fr = f(i).convert('L'); col = Image.new('RGB', (76, 16), C(P['lcd_fg']))
        sheet.paste(col, ((i % COLS) * 76, (i // COLS) * 16), fr)
    return sheet


# ---------- the faceplate look ----------
class Car(Style):
    title_font, label_font = 'Inter Medium', 'Inter Medium'
    def __init__(self, P):
        super().__init__(P); h = P['hue']; self.h = h; self.il = P['illum']; self.ilrgb = rgb(P['illum'])
        self.slot, self.edge, self.track, self.tick = '#050607', '#2c3136', '#16191d', '#3a4148'
        self.icon_col = P['illum']; self.unlit = '#4a5058'; self.lcd_edge = '#000000'
    def chrome(self, y0, y1):
        g = cairo.LinearGradient(0, y0, 0, y1)
        for t, col in ((0, '#f4f6f8'), (.35, '#b9bfc6'), (.5, '#8b9198'), (.65, '#d5d9de'), (1, '#737980')): g.add_color_stop_rgb(t, *rgb(col))
        return g
    def make_bg(self, which):
        img = Cv(275, 116); c = img.c; img.frect(0, 0, 275, 116, '#08090b')
        rpath(img, 1, 15, 273, 100, 7); c.set_source(self.chrome(15, 115)); c.fill()            # chrome bezel
        for k in range(0, 100, 1):                                                              # brushing
            c.rectangle(1, 15 + k + .5, 273, .25); c.set_source_rgba(1, 1, 1, .05 if k % 3 else .0); c.fill()
        rpath(img, 1.25, 15.25, 272.5, 99.5, 7); c.set_line_width(.5); c.set_source_rgba(0, 0, 0, .7); c.stroke()
        g = cairo.LinearGradient(0, 18, 0, 112); g.add_color_stop_rgb(0, *rgb('#1b1e22')); g.add_color_stop_rgb(.5, *rgb('#0b0c0e')); g.add_color_stop_rgb(1, *rgb('#020203'))
        rpath(img, 3.5, 17.5, 268, 95, 5); c.set_source(g); c.fill()                             # black panel
        g = cairo.LinearGradient(0, 17, 0, 60); g.add_color_stop_rgba(0, 1, 1, 1, .07); g.add_color_stop_rgba(1, 1, 1, 1, 0)
        rpath(img, 3.5, 17.5, 268, 42, 5); c.set_source(g); c.fill()
        rpath(img, 3.75, 17.75, 267.5, 94.5, 5); c.set_line_width(.5); c.set_source_rgba(0, 0, 0, .9); c.stroke()
        return img
    def lcd(self, img, x, y, w, h, r=2.0):
        c = img.c; rpath(img, x - .75, y - .75, w + 1.5, h + 1.5, r + .5); img.src('#000000'); c.fill()
        dot_grid(img, x, y, w, h, self.P)
        if self.P['positive']:  # backlight: brighter in the middle
            g = cairo.RadialGradient(x + w / 2, y + h / 2, 0, x + w / 2, y + h / 2, max(w, h) * .7); g.add_color_stop_rgba(0, 1, 1, 1, .10); g.add_color_stop_rgba(1, 0, 0, 0, .10)
            c.rectangle(x, y, w, h); c.set_source(g); c.fill()
    def panel(self, img, x, y, w, h, r, fill, edge):
        c = img.c; rpath(img, x, y, w, h, r); img.src('#030304'); c.fill()
        rpath(img, x + .25, y + .25, w - .5, h - .5, r - .25); c.set_line_width(.5); img.src('#2c3136'); c.stroke()
    def label(self, img, x, y, s, anchor='left', cap=3.6, col=None):
        text(img, x, y, s, col or self.P['label'], cap=cap, font=self.label_font, track=.45, anchor=anchor)
    def button(self, w, h, pressed=False, on=False, at=None):
        img = self.crop(*at, w, h) if at else Cv(w, h, '#08090b'); c = img.c; r = 2.2
        rpath(img, .4, .6, w - .8, h - .8, r); c.set_source_rgba(0, 0, 0, .8); c.fill()       # shadow
        g = cairo.LinearGradient(0, 0, 0, h)
        for t, col in ((0, '#3a3f45' if not pressed else '#2a2e33'), (.5, '#202327' if not pressed else '#17191c'), (1, '#121416')): g.add_color_stop_rgb(t, *rgb(col))
        rpath(img, .5, .3, w - 1, h - 1.1, r); c.set_source(g); c.fill()
        g = cairo.LinearGradient(0, 0, 0, h * .45); g.add_color_stop_rgba(0, 1, 1, 1, .16); g.add_color_stop_rgba(1, 1, 1, 1, 0)
        rpath(img, 1, .6, w - 2, h * .45, r - .4); c.set_source(g); c.fill()
        il = self.ilrgb; k = 1.0 if (on or pressed) else .55                                    # backlit strip
        c.save(); c.set_operator(ADD); rpath(img, 3, h - 3.2, w - 6, 1.6, .8); c.set_source_rgba(*il, .35 * k); c.fill()
        c.rectangle(3.5, h - 2.8, w - 7, .8); c.set_source_rgba(*il, .9 * k); c.fill(); c.restore()
        rpath(img, .75, .55, w - 1.5, h - 1.6, r); c.set_line_width(.5); c.set_source_rgba(0, 0, 0, .9); c.stroke()
        return img
    def icon(self, img, kind, X, Y, pressed=False, s=.72):
        c = img.c; Y -= 1; c.save(); c.set_operator(ADD)
        g = cairo.RadialGradient(X, Y, 0, X, Y, 6); g.add_color_stop_rgba(0, *self.ilrgb, .30 if pressed else .2); g.add_color_stop_rgba(1, 0, 0, 0, 0)
        c.rectangle(X - 7, Y - 7, 14, 14); c.set_source(g); c.fill(); c.restore()
        GH.icon(img, kind, X, Y, mix(self.il, '#ffffff', .35 if pressed else 0), s)
    def led(self, img, x, y, on):
        if on:
            g = cairo.RadialGradient(x, y, 0, x, y, 3); g.add_color_stop_rgba(0, *self.ilrgb, .7); g.add_color_stop_rgba(1, 0, 0, 0, 0)
            img.c.rectangle(x - 4, y - 4, 8, 8); img.c.set_source(g); img.c.fill()
        img.circle(x, y - .7, 1.05, mix(self.il, '#ffffff', .3) if on else '#2a2e33')
    def btn_text_col(self, on): return mix(self.il, '#ffffff', .45) if on else self.il
    def knob(self, t, cx, cy, r, pressed):
        c = t.c; g = cairo.RadialGradient(cx - r * .35, cy - r * .4, 0, cx, cy, r)
        for k, col in ((0, '#ffffff'), (.5, '#c3c9cf'), (1, '#5f656c')): g.add_color_stop_rgb(k, *rgb(col))
        c.arc(cx, cy, r, 0, 2 * math.pi); c.set_source(g); c.fill()
        c.arc(cx, cy, r * .45, 0, 2 * math.pi); t.src(self.il, .9 if pressed else .7); c.fill()
    def pill(self, t, x, y, w, h, pressed):
        rpath(t, x, y, w, h, h / 2); t.c.set_source(self.chrome(y, y + h)); t.c.fill()
        t.frect(x + w / 2 - .25, y + .6, .5, h - 1.2, self.il, .9 if pressed else .6)
    def fill_bar(self, img, x, y, w, h, c0, c1, vertical=False):
        c = img.c; c.save(); c.set_operator(ADD)
        if vertical:
            yy = y + h
            while yy - 1.3 >= y - .01: c.rectangle(x - .3, yy - 1.3, w + .6, 1.0); yy -= 1.6
        else:
            xx = x
            while xx + 1.3 <= x + w + .01: c.rectangle(xx, y - .3, 1.0, h + .6); xx += 1.6
        c.set_source_rgba(*self.ilrgb, .95); c.fill_preserve(); c.set_source_rgba(*self.ilrgb, .25); c.set_line_width(1.2); c.stroke()
        c.restore()
    def title_bar(self, sel, label, which='main'):
        t = Cv(275, 14); t.vgrad((0, 0, 274, 13), '#1c1f23', '#050607'); t.vgrad((0, 0, 274, 5), '#2a2e33', '#1c1f23')
        t.c.rectangle(0, 13.25, 275, .75); t.c.set_source(self.chrome(13, 14)); t.c.fill()
        text(t, 137.5, 4.6, label, '#e6eaee' if sel else '#7a828a', cap=4.2, font='Inter SemiBold', track=1.6, anchor='center')
        return t
    def caption(self, glyph, pressed):
        b = Cv(9, 9, '#101215'); rpath(b, .5, .5, 8, 8, 1.6); b.c.set_source(self.chrome(.5, 8.5) if not pressed else self.chrome(8.5, .5)); b.c.fill()
        GM.caption_glyph(b, glyph, '#15181b', .8)
        return b
    def pl_top(self, w, sel, title=None):
        t = Cv(w, 20); t.vgrad((0, 0, w - 1, 19), '#1c1f23', '#050607'); t.vgrad((0, 0, w - 1, 6), '#2a2e33', '#1c1f23')
        t.c.rectangle(0, 19, w, 1); t.c.set_source(self.chrome(19, 20)); t.c.fill()
        if title: text(t, w / 2, 7.6, title, '#e6eaee' if sel else '#7a828a', cap=4.0, font='Inter SemiBold', track=1.4, anchor='center')
        return t
    def pl_fill(self): return '#050607'
    def pl_bottom_bg(self, b, w):
        b.vgrad((0, 0, w - 1, 37), '#0d0f11', '#1a1d21'); b.c.rectangle(0, 0, w, 1); b.c.set_source(self.chrome(0, 1)); b.c.fill()
    def clutter(self, cl): self.panel(cl, 0, 0, 8, 43, 2, self.slot, self.edge)


def make_main(S):
    P = S.P; img = S.crop('main', 0, 0, 275, 116); c = img.c
    rpath(img, 16, 19.5, 255, 35, 3.5); img.src('#000000'); c.fill()                          # the display window
    g = cairo.LinearGradient(0, 19.5, 0, 40); g.add_color_stop_rgba(0, 1, 1, 1, .10); g.add_color_stop_rgba(1, 1, 1, 1, 0)
    rpath(img, 16.25, 19.75, 254.5, 34.5, 3.4); c.set_line_width(.5); c.set_source(g); c.stroke()
    S.lcd(img, 20, 22, 85, 41, 1); S.lcd(img, 108, 23, 159, 14, 1); S.lcd(img, 108, 40, 20, 11, 1); S.lcd(img, 153, 40, 16, 11, 1)
    img.circle(73, 31, .8, P['lcd_fg']); img.circle(73, 36, .8, P['lcd_fg'])
    S.label(img, 130.5, 43.6, 'kbps', col=P['label']); S.label(img, 171.5, 43.6, 'khz', col=P['label'])
    # the big volume dial, with its light ring
    cx, cy, r = 256.5, 99, 11.5
    c.save(); c.set_operator(ADD); g = cairo.RadialGradient(cx, cy, r * .6, cx, cy, r * 1.35); g.add_color_stop_rgba(0, *S.ilrgb, .0); g.add_color_stop_rgba(.55, *S.ilrgb, .55); g.add_color_stop_rgba(1, *S.ilrgb, 0)
    c.arc(cx, cy, r * 1.35, 0, 2 * math.pi); c.set_source(g); c.fill(); c.restore()
    c.arc(cx, cy, r, 0, 2 * math.pi); c.set_source(S.chrome(cy - r, cy + r)); c.fill()
    c.arc(cx, cy, r * .78, 0, 2 * math.pi); img.src(P['illum']); c.fill()
    g = cairo.RadialGradient(cx - 2, cy - 3, 0, cx, cy, r * .7)
    for k, col in ((0, '#3a3f45'), (.7, '#121416'), (1, '#050607')): g.add_color_stop_rgb(k, *rgb(col))
    c.arc(cx, cy, r * .7, 0, 2 * math.pi); c.set_source(g); c.fill()
    for k in range(24):
        a = k / 24 * 2 * math.pi; c.move_to(cx + math.cos(a) * r * .45, cy + math.sin(a) * r * .45); c.line_to(cx + math.cos(a) * r * .66, cy + math.sin(a) * r * .66)
    c.set_line_width(.35); c.set_source_rgba(1, 1, 1, .07); c.stroke()
    c.arc(cx + 4.2, cy - 4.2, .8, 0, 2 * math.pi); img.src(P['illum']); c.fill()
    # printed markings
    S.label(img, 18, 108.2, '4 × 50 W', cap=3.0); S.label(img, 60, 108.2, 'MP3 · WMA · AAC · FLAC', cap=3.0, col='#8a929a')
    return img


def build(P, out):
    P.update(palette(P['name'], P['hue'], P.get('cat', '')))
    S = Car(P)
    hd, px = GM.sheets(S)
    hd['main'] = make_main(S)
    # small displays as dot matrix: the classic pixel font and digits, drawn dot by dot
    for n, mk in (('text', G1.make_text), ('numbers', G1.make_numbers), ('playpaus', G1.make_playpaus)):
        pic = mk(P); px[n] = pic; cv = Cv(*pic.size); dots(cv, pic, P=P); hd[n] = cv
    kind = ANIMS.get(P['hue'], 'city'); sheet = anim_sheet(kind, P)
    acv = Cv(*sheet.size); dots(acv, sheet, P=P)
    extra = {'anim.bmp': G1.save_bmp(sheet), 'anim@4x.png': acv.png(), 'anim.txt': 'frames=%d\r\nfps=%d\r\n' % (FRAMES, FPS)}
    GM.write_wsz(P, hd, px, out, extra)
