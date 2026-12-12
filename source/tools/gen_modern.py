#!/usr/bin/env python3
"""Built-in skins drawn entirely at high resolution (cairo), in three families:

  neon   black glass with sweeping light streaks, see-through glass buttons, thin lettering
  aero   frosted glass over a bright wallpaper with light rays, white panels, glowing caption text
  car    car-stereo faceplate: chrome and black, backlit buttons, dot-matrix display with an animation

Each skin is a palette entry in gen_skins.SKINS with builder='neon' | 'aero' | 'car' and a hue.
The pixel-look sheets are the same art reduced to 1x, with the classic pixel font for the small displays.
"""
import colorsys, io, math, os, random, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from PIL import Image, ImageDraw
import gen_skins as G1
import gen_hd as GH
from gen_skins import ramp, mix, C
from gen_hd import Cv, rgb, K

ADD = cairo.OPERATOR_ADD


def hsv(h, s, v):
    r, g, b = colorsys.hsv_to_rgb((h % 360) / 360, min(1, max(0, s)), min(1, max(0, v)))
    return '#%02x%02x%02x' % (round(r * 255), round(g * 255), round(b * 255))


def text(img, x, y, s, col, cap=4.2, font='Inter Medium', track=.6, anchor='left', glow=None, a=1.0, upper=True):
    """Letter-spaced text; y is the top of the capitals. glow = (operator, colour, alpha)."""
    c = img.c; s = s.upper() if upper else s
    c.select_font_face(font, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(cap / .727)
    adv = [c.text_extents(ch)[4] for ch in s]; w = sum(adv) + track * (len(s) - 1)
    x0 = x - w / 2 if anchor == 'center' else x - w if anchor == 'right' else x
    def path():
        c.new_path(); px = x0
        for ch, ad in zip(s, adv): c.move_to(px, y + cap); c.text_path(ch); px += ad + track
    if glow:
        op, gcol, ga = glow[:3]; sc = glow[3] if len(glow) > 3 else 1.0; c.save()
        if op == 'add': c.set_operator(ADD)
        c.set_line_join(cairo.LINE_JOIN_ROUND)
        for lw, k in ((2.6, .4), (1.5, 1.0)): path(); c.set_line_width(lw * sc); img.src(gcol, ga * k); c.stroke()
        c.restore()
    path(); img.src(col, a); c.fill()
    return w


def rpath(img, x, y, w, h, r): img.rrect_path(x, y, w, h, max(.01, min(r, w / 2, h / 2)))


def to_pil(cv):
    """The sheet as a PIL image: RGB, or RGBA when it has see-through parts."""
    cv.s.flush()
    if cv.alpha: return Image.frombuffer('RGBA', (cv.w * K, cv.h * K), bytes(cv.s.get_data()), 'raw', 'BGRa', cv.s.get_stride(), 1).copy()
    return Image.frombuffer('RGB', (cv.w * K, cv.h * K), bytes(cv.s.get_data()), 'raw', 'BGRX', cv.s.get_stride(), 1).copy()


# ============================================================== styles
class Style:
    """Shared layout; each family overrides the look."""
    title_font, label_font = 'Inter Light', 'Inter Medium'
    def __init__(self, P): self.P = P; self._bg = {}
    def bg(self, which):
        if which not in self._bg: self._bg[which] = self.make_bg(which)
        return self._bg[which]
    def crop(self, which, x, y, w, h): return self.bg(which).crop(x, y, x + w, y + h)
    # hooks
    def make_bg(self, which): raise NotImplementedError
    def lcd(self, img, x, y, w, h, r=2.0): self.panel(img, x, y, w, h, r, self.P['lcd_bg'], self.lcd_edge)
    def panel(self, img, x, y, w, h, r, fill, edge):
        rpath(img, x, y, w, h, r); img.src(fill); img.c.fill()
        rpath(img, x + .25, y + .25, w - .5, h - .5, r - .25); img.c.set_line_width(.5); img.src(edge); img.c.stroke()
    def label(self, img, x, y, s, anchor='left', cap=3.8, col=None):
        text(img, x, y, s, col or self.P['label'], cap=cap, font=self.label_font, track=.5, anchor=anchor, glow=self.label_glow)
    label_glow = None
    def icon(self, img, kind, X, Y, pressed=False, s=.8): GH.icon(img, kind, X, Y, self.icon_col, s)


class Neon(Style):
    """Black glass, light streaks in one hue."""
    def __init__(self, P):
        super().__init__(P); h = P['hue']; self.h = h
        self.glow = rgb(hsv(h + 4, .70, 1.0)); self.glow_hex = hsv(h + 4, .70, 1.0)
        self.deep, self.bright, self.light = hsv(h + 17, .93, 1.0), hsv(h - 13, .64, 1.0), hsv(h - 12, .25, 1.0)
        self.edge, self.track, self.slot = hsv(h + 2, .82, .44), hsv(h + 3, .83, .27), hsv(h + 8, .77, .05)
        self.dim, self.unlit, self.tick = hsv(h - 1, .49, .56), hsv(h - 1, .62, .44), hsv(h + 1, .71, .56)
        self.lcd_edge = self.edge; self.icon_col = P['btn_fg']
        self.label_glow = None
    @staticmethod
    def palette(name, h, cat):
        return dict(name=name, builder='neon', hue=h, cat=cat, lcd_bg='#000000', lcd_fg=hsv(h - 17, .55, 1.0), lcd_dim=hsv(h + 3, .85, .16),
                    label=hsv(h - 5, .42, .91), title_fg=hsv(h - 5, .16, 1.0), btn_fg=hsv(h, .09, 1.0), btn_on=(hsv(h + 8, .91, .5), hsv(h + 2, .93, .82)),
                    acc=(hsv(h + 10, .88, 1.0), hsv(h - 20, .75, 1.0)), vis=ramp(hsv(h - 17, .08, 1), hsv(h - 16, .76, 1), hsv(h + 14, .9, 1)),
                    osc=[hsv(h - 17, .5, 1)] * 5, peak='#ffffff', frame=('#05080f', '#000000'),
                    pl=dict(normal=hsv(h - 5, .42, .91), current=hsv(h - 17, .08, 1), bg='#000000', sel=hsv(h + 3, .88, .31)))
    def make_bg(self, which):
        img = Cv(275, 116); img.vgrad((0, 0, 274, 115), hsv(self.h + 8, .67, .06), '#000000')
        c = img.c; rnd = random.Random(3 if which == 'main' else 11); gx, gy = (250, 52) if which == 'main' else (60, 60)
        c.save(); c.set_operator(ADD)
        g = cairo.RadialGradient(gx, gy, 0, gx, gy, 120); g.add_color_stop_rgba(0, *[v * .85 for v in rgb(self.deep)], .30); g.add_color_stop_rgba(.5, *[v * .45 for v in rgb(self.deep)], .10); g.add_color_stop_rgba(1, 0, 0, 0, 0)
        c.rectangle(0, 0, 275, 116); c.set_source(g); c.fill()
        for i in range(16):
            d = rnd.uniform(-1, 1)
            p0 = (145 + 45 * d + rnd.uniform(-12, 12), 140); p3 = (288 + 14 * d + rnd.uniform(-6, 30), -25)
            p1 = (p0[0] + 72 + 22 * rnd.uniform(-1, 1), 112 - 12 * d); p2 = (p3[0] - 18 + 12 * rnd.uniform(-1, 1), 46 + 16 * rnd.uniform(-1, 1))
            if which == 'eq': p0, p1, p2, p3 = [(275 - x, y) for x, y in (p0, p1, p2, p3)]
            bright = rnd.uniform(.3, 1.0) ** 1.3; base = mix(self.deep, self.bright, rnd.random() ** 1.8)
            for w, a, col in ((5.0, .035, base), (2.6, .07, base), (1.2, .18, mix(base, self.light, .4)), (.38, .85, mix(base, '#ffffff', .65))):
                lg = cairo.LinearGradient(*p0, *p3)
                for t, k in ((0, 0), (.3, .55), (.55, 1), (.8, .85), (1, .25)): lg.add_color_stop_rgba(t, *rgb(col), a * bright * k)
                c.move_to(*p0); c.curve_to(*p1, *p2, *p3); c.set_line_width(w); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_source(lg); c.stroke()
        c.restore()
        c.rectangle(.25, .25, 274.5, 115.5); c.set_line_width(.5); img.src(self.edge); c.stroke()
        return img
    def button(self, w, h, pressed=False, on=False, at=None):
        img = self.crop(*at, w, h) if at else Cv(w, h)
        if not at: img.vgrad((0, 0, w - 1, h - 1), '#05080f', '#000000')
        c = img.c; r = min(h / 2, 5)
        rpath(img, .5, .5, w - 1, h - 1, r); img.src('#000000', .45); c.fill()
        if on or pressed:
            g = cairo.LinearGradient(0, 0, 0, h); a, b = self.P['btn_on']
            g.add_color_stop_rgba(0, *rgb(b), .75 if on else .35); g.add_color_stop_rgba(1, *rgb(a), .75 if on else .35); rpath(img, .5, .5, w - 1, h - 1, r); c.set_source(g); c.fill()
        g = cairo.LinearGradient(0, 0, 0, h / 2); g.add_color_stop_rgba(0, 1, 1, 1, .10); g.add_color_stop_rgba(1, 1, 1, 1, 0)
        rpath(img, 1, 1, w - 2, h / 2, r - .5); c.set_source(g); c.fill()
        if on: c.save(); c.set_operator(ADD); rpath(img, .75, .75, w - 1.5, h - 1.5, r); c.set_line_width(1.6); c.set_source_rgba(*self.glow, .35); c.stroke(); c.restore()
        rpath(img, .75, .75, w - 1.5, h - 1.5, r); c.set_line_width(.5); c.set_source_rgba(*self.glow, .95 if on else .7 if pressed else .5); c.stroke()
        return img
    def icon(self, img, kind, X, Y, pressed=False, s=.8):
        c = img.c; c.save(); c.set_operator(ADD)
        g = cairo.RadialGradient(X, Y, 0, X, Y, 7); g.add_color_stop_rgba(0, *self.glow, .22); g.add_color_stop_rgba(1, 0, 0, 0, 0)
        c.rectangle(X - 8, Y - 8, 16, 16); c.set_source(g); c.fill(); c.restore()
        GH.icon(img, kind, X, Y, self.P['btn_fg'], s)
    def led(self, img, x, y, on):
        if on:
            g = cairo.RadialGradient(x, y, 0, x, y, 3.2); g.add_color_stop_rgba(0, *rgb(self.P['lcd_fg']), .6); g.add_color_stop_rgba(1, 0, 0, 0, 0)
            img.c.rectangle(x - 4, y - 4, 8, 8); img.c.set_source(g); img.c.fill()
        img.circle(x, y, 1.1, hsv(self.h - 26, .5, 1) if on else hsv(self.h + 1, .73, .38))
    def btn_text_col(self, on): return '#ffffff' if on else self.P['btn_fg']
    def knob(self, t, cx, cy, r, pressed):
        c = t.c; c.save(); c.set_operator(ADD)
        g = cairo.RadialGradient(cx, cy, 0, cx, cy, r * 2.2); g.add_color_stop_rgba(0, *self.glow, .55 if pressed else .4); g.add_color_stop_rgba(1, 0, 0, 0, 0)
        c.rectangle(0, 0, t.w, t.h); c.set_source(g); c.fill(); c.restore()
        g = cairo.RadialGradient(cx - r * .3, cy - r * .35, 0, cx, cy, r); g.add_color_stop_rgb(0, 1, 1, 1); g.add_color_stop_rgb(1, *rgb(hsv(self.h - 11, .44 if not pressed else .62, 1)))
        c.arc(cx, cy, r, 0, 2 * math.pi); c.set_source(g); c.fill()
    def pill(self, t, x, y, w, h, pressed): rpath(t, x, y, w, h, h / 2); t.src(hsv(self.h - 12, .38 if not pressed else .56, 1)); t.c.fill()
    def fill_bar(self, img, x, y, w, h, c0, c1, vertical=False):
        c = img.c; g = cairo.LinearGradient(x, y, x, y + h) if vertical else cairo.LinearGradient(x, y, x + w, y)
        g.add_color_stop_rgb(0, *rgb(c0)); g.add_color_stop_rgb(1, *rgb(c1))
        c.save(); c.set_operator(ADD); rpath(img, x - 1, y - 1, w + 2, h + 2, (min(w, h) + 2) / 2); c.set_source_rgba(*self.glow, .22); c.fill(); c.restore()
        rpath(img, x, y, w, h, min(w, h) / 2); c.set_source(g); c.fill()
    def title_bar(self, sel, label, which='main'):
        t = Cv(275, 14); t.vgrad((0, 0, 274, 13), hsv(self.h + 8, .7, .055), '#000000')
        g = cairo.LinearGradient(0, 0, 275, 0)
        for x, a in ((0, 0), (.3, .9 if sel else .35), (.7, .9 if sel else .35), (1, 0)): g.add_color_stop_rgba(x, *self.glow, a)
        t.c.rectangle(0, 13.5, 275, .5); t.c.set_source(g); t.c.fill()
        text(t, 137.5, 4.6, label, self.P['title_fg'] if sel else self.dim, cap=4.4, font=self.title_font, track=2.2, anchor='center', glow=('add', self.glow_hex, .25) if sel else None)
        return t
    def caption(self, glyph, pressed):
        b = Cv(9, 9); b.vgrad((0, 0, 8, 8), hsv(self.h + 8, .7, .055), hsv(self.h + 8, .7, .035))
        if pressed: rpath(b, .5, .5, 8, 8, 2); b.src(self.P['btn_on'][1], .45); b.c.fill()
        caption_glyph(b, glyph, '#ffffff' if pressed else self.P['label'], .6)
        return b
    def pl_top(self, w, sel, title=None):
        t = Cv(w, 20); t.vgrad((0, 0, w - 1, 19), hsv(self.h + 8, .7, .055), '#000000')
        t.frect(0, 19.5, w, .5, mix(tuple(int(v * 255) for v in self.glow), '#000000', .1 if sel else .6))
        if title: text(t, w / 2, 7.6, title, self.P['title_fg'] if sel else self.dim, cap=4.2, font=self.title_font, track=1.8, anchor='center', glow=('add', self.glow_hex, .25) if sel else None)
        return t
    def pl_fill(self): return '#000000'
    def pl_bottom_bg(self, b, w): b.vgrad((0, 0, w - 1, 37), '#000000', hsv(self.h + 8, .7, .055)); b.frect(0, 0, w, .5, self.edge)
    def clutter(self, cl): self.panel(cl, 0, 0, 8, 43, 2, self.slot, self.edge)


class Aero(Style):
    """Frosted glass over a bright wallpaper."""
    title_font, label_font = 'Inter', 'Inter Medium'
    def __init__(self, P):
        super().__init__(P); h = P['hue']; self.h = h
        self.lcd_edge = hsv(h, .35, .72); self.icon_col = hsv(h, .85, .30); self.edge = hsv(h, .35, .72)
        self.slot = '#ffffff'; self.ink = hsv(h, .85, .14); self.track = hsv(h, .08, .86); self.tick = hsv(h, .3, .75)
        self.label_glow = ('over', '#ffffff', .7, .42)
    @staticmethod
    def palette(name, h, cat):
        return dict(name=name, builder='aero', hue=h, cat=cat, lcd_bg='#ffffff', lcd_fg=hsv(h, .9, .45), lcd_dim=hsv(h, .07, .97),
                    label=hsv(h, .85, .14), title_fg='#000000', btn_fg=hsv(h, .85, .30), btn_on=(hsv(h, .55, .95), hsv(h, .30, 1.0)),
                    acc=(hsv(h, .75, .85), hsv(h, .9, .5)), vis=ramp(hsv(h - 10, .35, 1), hsv(h, .78, .95), hsv(h + 5, .9, .5)),
                    osc=[hsv(h, .9, .45)] * 5, peak=hsv(h, .9, .35), frame=(hsv(h, .6, .9), hsv(h, .8, .6)),
                    pl=dict(normal='#1a1a1a', current=hsv(h, .9, .7), bg='#ffffff', sel=hsv(h, .2, 1.0)))
    def wallpaper(self, img, seed, light):
        c = img.c; h = self.h; W, H = img.w, img.h; lx, ly = light; rnd = random.Random(seed)
        g = cairo.LinearGradient(0, 0, W * .6, H); g.add_color_stop_rgb(0, *rgb(hsv(h + 4, .95, .55))); g.add_color_stop_rgb(1, *rgb(hsv(h - 4, .9, .78)))
        c.rectangle(0, 0, W, H); c.set_source(g); c.fill()
        g = cairo.RadialGradient(lx, ly, 0, lx, ly, 170)
        for t, col, a in ((0, hsv(h - 12, .12, 1), 1), (.10, hsv(h - 8, .45, 1), .85), (.35, hsv(h - 4, .8, .95), .45), (1, hsv(h, .9, .7), 0)): g.add_color_stop_rgba(t, *rgb(col), a)
        c.rectangle(0, 0, W, H); c.set_source(g); c.fill()
        c.save(); c.set_operator(ADD)
        for i in range(11):  # light rays from the bright spot
            ang = -2.6 + i * .52 + rnd.uniform(-.12, .12); spread = rnd.uniform(.03, .07); L = 260
            pts = [(lx, ly), (lx + L * math.cos(ang - spread), ly + L * math.sin(ang - spread)), (lx + L * math.cos(ang + spread), ly + L * math.sin(ang + spread))]
            rg = cairo.RadialGradient(lx, ly, 0, lx, ly, L); rg.add_color_stop_rgba(0, 1, 1, 1, .16); rg.add_color_stop_rgba(.5, 1, 1, 1, .05); rg.add_color_stop_rgba(1, 1, 1, 1, 0)
            img.poly_path(pts); c.set_source(rg); c.fill()
        for k in range(3):  # sweeping soft bands of light
            y0 = 70 + k * 14
            for w, a in ((22, .05), (10, .07), (3, .10)):
                c.move_to(-20, y0 + 30); c.curve_to(80, y0 - 10, 170, ly + 30 - k * 6, 300, ly - 40 + k * 8); c.set_line_width(w); c.set_source_rgba(1, 1, 1, a); c.stroke()
        for i in range(14):  # bokeh
            x, y, r = rnd.uniform(0, W), rnd.uniform(0, H), rnd.uniform(2, 8)
            rg = cairo.RadialGradient(x, y, 0, x, y, r); rg.add_color_stop_rgba(0, 1, 1, 1, .05); rg.add_color_stop_rgba(.85, 1, 1, 1, .09); rg.add_color_stop_rgba(1, 1, 1, 1, 0)
            c.arc(x, y, r, 0, 2 * math.pi); c.set_source(rg); c.fill()
        c.restore()
    def glass_sheen(self, img, x0=0, y0=0, w=None, h=None):
        """Frost and the diagonal streaks of glass."""
        c = img.c; w = img.w if w is None else w; h = img.h if h is None else h
        c.save(); c.rectangle(x0, y0, w, h); c.clip()
        c.rectangle(x0, y0, w, h); c.set_source_rgba(1, 1, 1, .12); c.fill()
        for x, ww, a in ((30, 16, .07), (60, 6, .08), (150, 26, .06), (190, 8, .07), (240, 14, .05)):
            img.poly_path([(x, y0 - 2), (x + ww, y0 - 2), (x + ww - 70, y0 + h + 2), (x - 70, y0 + h + 2)]); c.set_source_rgba(1, 1, 1, a); c.fill()
        g = cairo.LinearGradient(0, y0, 0, y0 + 12); g.add_color_stop_rgba(0, 1, 1, 1, .35); g.add_color_stop_rgba(1, 1, 1, 1, 0)
        c.rectangle(x0, y0, w, 12); c.set_source(g); c.fill()
        c.restore()
    def make_bg(self, which):
        img = Cv(275, 116); self.wallpaper(img, 5 if which == 'main' else 9, (185, 40) if which == 'main' else (70, 45)); self.glass_sheen(img)
        c = img.c; c.rectangle(.25, .25, 274.5, 115.5); c.set_line_width(.5); c.set_source_rgba(0, 0, 0, .65); c.stroke()
        c.rectangle(.75, .75, 273.5, 114.5); c.set_line_width(.5); c.set_source_rgba(1, 1, 1, .55); c.stroke()
        return img
    def lcd(self, img, x, y, w, h, r=2.0):
        c = img.c; rpath(img, x - .5, y - .5, w + 1, h + 1, r + .5); c.set_source_rgba(1, 1, 1, .45); c.fill()
        g = cairo.LinearGradient(0, y, 0, y + h); g.add_color_stop_rgb(0, *rgb(hsv(self.h, .03, 1))); g.add_color_stop_rgb(1, 1, 1, 1)
        rpath(img, x, y, w, h, r); c.set_source(g); c.fill()
        rpath(img, x + .25, y + .25, w - .5, h - .5, r - .25); c.set_line_width(.5); img.src(self.lcd_edge); c.stroke()
    def panel(self, img, x, y, w, h, r, fill, edge): self.lcd(img, x, y, w, h, r)
    def button(self, w, h, pressed=False, on=False, at=None):
        img = self.crop(*at, w, h) if at else Cv(w, h)
        if not at: self.wallpaper(img, 2, (w * .7, -10)); self.glass_sheen(img)
        c = img.c; r = 3; hh = self.h
        if pressed: tops, bots = (hsv(hh, .45, .97), .95), (hsv(hh, .7, .85), .95)
        elif on: tops, bots = (hsv(hh, .18, 1), .95), (hsv(hh, .45, 1), .95)
        else: tops, bots = ('#ffffff', .80), (hsv(hh, .22, 1), .55)
        g = cairo.LinearGradient(0, 0, 0, h); g.add_color_stop_rgba(0, *rgb(tops[0]), tops[1]); g.add_color_stop_rgba(.48, *rgb(mix(tops[0], bots[0], .3)), (tops[1] + bots[1]) / 2)
        g.add_color_stop_rgba(.52, *rgb(mix(tops[0], bots[0], .7)), bots[1]); g.add_color_stop_rgba(1, *rgb(bots[0]), bots[1])
        rpath(img, .5, .5, w - 1, h - 1, r); c.set_source(g); c.fill()
        if on:
            rg = cairo.RadialGradient(w / 2, h, 0, w / 2, h, w * .6); rg.add_color_stop_rgba(0, *rgb(hsv(hh - 10, .5, 1)), .65); rg.add_color_stop_rgba(1, 1, 1, 1, 0)
            rpath(img, .5, .5, w - 1, h - 1, r); c.set_source(rg); c.fill()
        rpath(img, 1, 1, w - 2, h - 2, r - .5); c.set_line_width(.5); c.set_source_rgba(1, 1, 1, .9); c.stroke()
        rpath(img, .5, .5, w - 1, h - 1, r); c.set_line_width(.5); img.src(hsv(hh, .6, .45), .85); c.stroke()
        return img
    def icon(self, img, kind, X, Y, pressed=False, s=.8):
        c = img.c; c.save(); c.translate(0, .45); GH.icon(img, kind, X, Y, '#ffffff', s); c.restore()  # embossed: a white shadow under the symbol
        GH.icon(img, kind, X, Y, self.icon_col, s)
    def led(self, img, x, y, on):
        if on:
            g = cairo.RadialGradient(x, y, 0, x, y, 3); g.add_color_stop_rgba(0, .3, 1, .4, .7); g.add_color_stop_rgba(1, 0, 0, 0, 0)
            img.c.rectangle(x - 4, y - 4, 8, 8); img.c.set_source(g); img.c.fill()
        img.circle(x, y, 1.15, '#2fd14a' if on else '#9aa9b8'); img.circle(x - .35, y - .35, .4, '#ffffff', .8)
    def btn_text_col(self, on): return self.ink
    def knob(self, t, cx, cy, r, pressed):
        c = t.c; rpath(t, cx - r * .75, cy - r, r * 1.5, r * 2, 1.4)
        g = cairo.LinearGradient(0, cy - r, 0, cy + r); g.add_color_stop_rgb(0, 1, 1, 1); g.add_color_stop_rgb(.5, *rgb(hsv(self.h, .12, .98))); g.add_color_stop_rgb(1, *rgb(hsv(self.h, .35 if not pressed else .55, .92)))
        c.set_source(g); c.fill_preserve(); c.set_line_width(.5); t.src(hsv(self.h, .65, .55)); c.stroke()
    def pill(self, t, x, y, w, h, pressed):
        rpath(t, x, y, w, h, 1.6); g = cairo.LinearGradient(0, y, 0, y + h); g.add_color_stop_rgb(0, 1, 1, 1); g.add_color_stop_rgb(1, *rgb(hsv(self.h, .35 if not pressed else .55, .95)))
        t.c.set_source(g); t.c.fill_preserve(); t.c.set_line_width(.5); t.src(hsv(self.h, .65, .55)); t.c.stroke()
    def fill_bar(self, img, x, y, w, h, c0, c1, vertical=False):
        c = img.c; rpath(img, x, y, w, h, .8)
        g = cairo.LinearGradient(x, y, x + w, y) if vertical else cairo.LinearGradient(x, y, x, y + h)
        g.add_color_stop_rgb(0, *rgb(hsv(self.h - 8, .35, 1))); g.add_color_stop_rgb(.45, *rgb(hsv(self.h, .7, .97))); g.add_color_stop_rgb(1, *rgb(hsv(self.h + 4, .85, .8)))
        c.set_source(g); c.fill()
    def title_bar(self, sel, label, which='main'):
        t = self.crop(which, 0, 0, 275, 14) if which in ('main', 'eq') else Cv(275, 14)
        if not sel: t.c.rectangle(0, 0, 275, 14); t.c.set_source_rgba(1, 1, 1, .35); t.c.fill()
        text(t, 137.5, 4.4, label, '#000000' if sel else '#4a5560', cap=4.3, font=self.title_font, track=.5, anchor='center', glow=('over', '#ffffff', .85), upper=False)
        return t
    def caption(self, glyph, pressed):
        b = Cv(9, 9); c = b.c; close = glyph == 'x'
        if close: top, bot = ('#f0a493', '#c8361f') if not pressed else ('#d86a52', '#9c1f0c')
        else: top, bot = (hsv(self.h, .10, 1), hsv(self.h, .45, .85)) if not pressed else (hsv(self.h, .4, .9), hsv(self.h, .75, .6))
        b.paste(self.crop('main', 244, 3, 9, 9), 0, 0)
        g = cairo.LinearGradient(0, 0, 0, 9); g.add_color_stop_rgb(0, *rgb(top)); g.add_color_stop_rgb(.5, *rgb(mix(top, bot, .35))); g.add_color_stop_rgb(.52, *rgb(mix(top, bot, .75))); g.add_color_stop_rgb(1, *rgb(bot))
        rpath(b, .25, .25, 8.5, 8.5, 1.6); c.set_source(g); c.fill_preserve(); c.set_line_width(.5); c.set_source_rgba(0, 0, 0, .6); c.stroke()
        rpath(b, .8, .8, 7.4, 7.4, 1.2); c.set_line_width(.4); c.set_source_rgba(1, 1, 1, .7); c.stroke()
        caption_glyph(b, glyph, '#2a2a2a', 1.3, .5); caption_glyph(b, glyph, '#ffffff', .75)
        return b
    def pl_top(self, w, sel, title=None):
        t = Cv(w, 20); g = cairo.LinearGradient(0, 0, 0, 20); h = self.h
        g.add_color_stop_rgb(0, *rgb(hsv(h - 6, .35 if sel else .15, 1))); g.add_color_stop_rgb(.5, *rgb(hsv(h, .62 if sel else .3, .96))); g.add_color_stop_rgb(1, *rgb(hsv(h + 2, .75 if sel else .35, .86)))
        t.c.rectangle(0, 0, w, 20); t.c.set_source(g); t.c.fill()
        g = cairo.LinearGradient(0, 0, 0, 9); g.add_color_stop_rgba(0, 1, 1, 1, .45); g.add_color_stop_rgba(1, 1, 1, 1, .08); t.c.rectangle(0, 0, w, 9); t.c.set_source(g); t.c.fill()
        t.frect(0, 0, w, .5, '#ffffff', .7); t.frect(0, 19.5, w, .5, hsv(h, .6, .45))
        if title: text(t, w / 2, 7.4, title, '#000000' if sel else '#4a5560', cap=4.2, font=self.title_font, track=.5, anchor='center', glow=('over', '#ffffff', .85), upper=False)
        return t
    def pl_fill(self): return hsv(self.h, .55, .9)
    def pl_bottom_bg(self, b, w):
        g = cairo.LinearGradient(0, 0, 0, 38); h = self.h
        g.add_color_stop_rgb(0, *rgb(hsv(h, .5, .95))); g.add_color_stop_rgb(1, *rgb(hsv(h + 2, .75, .82))); b.c.rectangle(0, 0, w, 38); b.c.set_source(g); b.c.fill()
        b.frect(0, 0, w, .5, '#ffffff', .7)
    def clutter(self, cl): self.lcd(cl, 0, 0, 8, 43, 2)


def caption_glyph(b, glyph, col, w, off=0.0):
    o = off
    if glyph == 'x': b.line([(2.8 + o, 2.8 + o), (6.2 + o, 6.2 + o)], col, w); b.line([(6.2 + o, 2.8 + o), (2.8 + o, 6.2 + o)], col, w)
    elif glyph == '_': b.line([(2.6 + o, 6.0 + o), (6.4 + o, 6.0 + o)], col, w)
    elif glyph == 'o': b.c.rectangle(2.8 + o, 2.8 + o, 3.4, 3.4); b.c.set_line_width(w * .9); b.src(col); b.c.stroke()
    elif glyph == '^': b.line([(2.6 + o, 6.0 + o), (6.4 + o, 6.0 + o)], col, w * .9); b.line([(2.6 + o, 3.2 + o), (6.4 + o, 3.2 + o)], col, w * .9)


# ============================================================== sheets (same layout for every family)
def make_titlebar(S):
    P = S.P; img = Cv(344, 87, (0, 0, 0))
    for y in (0, 29, 57): img.paste(S.title_bar(True, 'LMPlayer'), 27, y)
    for y in (15, 42, 72): img.paste(S.title_bar(False, 'LMPlayer'), 27, y)
    for (x, y, g, p) in ((0, 0, 'o', 0), (0, 9, 'o', 1), (9, 0, '_', 0), (9, 9, '_', 1), (18, 0, 'x', 0), (18, 9, 'x', 1), (0, 18, '^', 0), (9, 18, '^', 1)):
        img.paste(S.caption(g, p), x, y)
    cl = S.crop('main', 10, 22, 8, 43); S.clutter(cl)
    for i, ch in enumerate('OAIDV'): text(cl, 4, 3.4 + i * 8, ch, P['label'], cap=3.6, anchor='center', track=0, font=S.label_font)
    img.paste(cl, 304, 0); img.paste(cl, 312, 0)
    return img

def make_main(S):
    P = S.P; img = S.crop('main', 0, 0, 275, 116)
    S.lcd(img, 20, 22, 85, 41, 3); S.lcd(img, 108, 23, 159, 14, 2.5); S.lcd(img, 108, 40, 20, 11, 2); S.lcd(img, 153, 40, 16, 11, 2)
    img.circle(73, 31, .8, P['lcd_fg']); img.circle(73, 36, .8, P['lcd_fg'])
    S.label(img, 130.5, 43.4, 'kbps'); S.label(img, 171.5, 43.4, 'khz')
    if hasattr(S, 'decorate_main'): S.decorate_main(img)
    return img

def make_cbuttons(S):
    img = Cv(136, 36)
    for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next']):
        w = 22 if k == 'next' else 23
        for pr in (0, 1):
            b = S.button(w, 18, pr, False, ('main', 16 + i * 23, 88)); S.icon(b, k, w / 2, 9 + pr * .5, pr); img.paste(b, i * 23, pr * 18)
    for pr in (0, 1):
        b = S.button(22, 16, pr, False, ('main', 136, 89)); S.icon(b, 'eject', 11, 8 + pr * .5, pr); img.paste(b, 114, pr * 16)
    return img

def make_monoster(S):
    P = S.P; img = Cv(58, 24)
    for row, lit in ((0, True), (12, False)):
        s = S.crop('main', 239, 41, 29, 12); S.label(s, 14.5, 4.2, 'stereo', 'center', col=P['acc'][1] if lit else getattr(S, 'unlit', '#7f8fa0')); img.paste(s, 0, row)
        m = S.crop('main', 212, 41, 27, 12); S.label(m, 13.5, 4.2, 'mono', 'center', col=getattr(S, 'unlit', '#7f8fa0')); img.paste(m, 29, row)
    return img

def thumb(S, w, h, pressed=False):
    t = Cv(w, h, alpha=True)
    if w > 20: S.pill(t, 3, h / 2 - 1.8, w - 6, 3.6, pressed)
    else: S.knob(t, w / 2, h / 2, min(w, h) / 2 - 1.6, pressed)
    return t

def make_posbar(S):
    img = Cv(307, 10, S.slot, alpha=True); img.paste(S.crop('main', 16, 72, 248, 10), 0, 0)
    S.panel(img, 0, 0, 248, 10, 2.5, S.slot, S.edge); img.frect(6, 4.75, 236, .5, getattr(S, 'track', S.edge))
    img.put(thumb(S, 29, 10), 248, 0); img.put(thumb(S, 29, 10, True), 278, 0)
    return img

def make_volume(S, bal=False):
    P = S.P; img = Cv(68, 433, S.slot, alpha=True)
    for i in range(28):
        t = i / 27; f = S.crop('main', 168 if bal else 107, 57, 68, 15)
        x0, x1 = (9, 47) if bal else (0, 68); S.panel(f, x0 + .5, 1, x1 - x0 - 1, 11, 5.5, S.slot, S.edge)
        rpath(f, x0 + 5, 6, x1 - x0 - 10, 1, .5); f.src(getattr(S, 'track', S.edge)); f.c.fill()
        a, b = (28 - t * 14, 28 + t * 14) if bal else (6, 6 + t * 56)
        if b - a > .3: S.fill_bar(f, a, 5.6, b - a, 1.8, P['acc'][0], P['acc'][1])
        img.paste(f, 0, i * 15)
    img.put(thumb(S, 14, 11), 15, 422); img.put(thumb(S, 14, 11, True), 0, 422)
    return img

LED_AT = {('REP', 28): ('main', 210, 89), ('SHUFFLE', 47): ('main', 164, 89), ('EQ', 23): ('main', 219, 58), ('PL', 23): ('main', 242, 58),
          ('ON', 26): ('eq', 14, 18), ('AUTO', 32): ('eq', 40, 18)}
def led_button(S, w, h, label, on, pressed):
    b = S.button(w, h, pressed, on, LED_AT.get((label, w))); S.led(b, 4.6, h / 2, on)
    text(b, 8.2 + (w - 8.2) / 2 - .6, (h - 3.8) / 2, label, S.btn_text_col(on), cap=3.8, anchor='center', track=.5, font=S.label_font)
    return b

def make_shufrep(S):
    img = Cv(92, 85)
    for r, (on, pr) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
        img.paste(led_button(S, 28, 15, 'REP', on, pr), 0, r * 15); img.paste(led_button(S, 47, 15, 'SHUFFLE', on, pr), 28, r * 15)
    for x, lab in ((0, 'EQ'), (23, 'PL')):
        img.paste(led_button(S, 23, 12, lab, 0, 0), x, 61); img.paste(led_button(S, 23, 12, lab, 1, 0), x, 73)
        img.paste(led_button(S, 23, 12, lab, 0, 1), x + 46, 61); img.paste(led_button(S, 23, 12, lab, 1, 1), x + 46, 73)
    return img

def make_eqmain(S, tb):
    P = S.P; img = Cv(275, 315, P['lcd_bg'], alpha=True); bg = S.crop('eq', 0, 0, 275, 116)
    S.lcd(bg, 85, 16, 115, 21, 2.5)
    for x in [21] + [78 + 18 * i for i in range(10)]: S.panel(bg, x - .5, 37.5, 15, 63, 3, S.slot, S.edge)
    S.label(bg, 28, 105, 'preamp', 'center')
    for i, lab in enumerate(['60', '170', '310', '600', '1K', '3K', '6K', '12K', '14K', '16K']): S.label(bg, 78 + 18 * i + 7, 105, lab, 'center')
    S.label(bg, 66, 40, '+12 dB', 'right'); S.label(bg, 66, 67.5, '0 dB', 'right'); S.label(bg, 66, 95, '−12 dB', 'right')
    img.paste(bg, 0, 0)
    img.paste(S.title_bar(True, 'Equalizer', 'eq'), 0, 134); img.paste(S.title_bar(False, 'Equalizer', 'eq'), 0, 149)
    img.paste(S.caption('x', False), 0, 116); img.paste(S.caption('x', True), 0, 125)
    for (x, on, pr) in ((10, 0, 0), (128, 0, 1), (69, 1, 0), (187, 1, 1)): img.paste(led_button(S, 26, 12, 'ON', on, pr), x, 119)
    for (x, on, pr) in ((36, 0, 0), (95, 1, 0), (154, 0, 1), (213, 1, 1)): img.paste(led_button(S, 32, 12, 'AUTO', on, pr), x, 119)
    vc = P['vis']
    for i in range(28):
        f = Cv(14, 63, S.slot); t = i / 27; top = (1 - t) * 56 + 3
        S.panel(f, .5, .5, 13, 62, 3, S.slot, S.edge)
        rpath(f, 6.5, 4, 1, 55, .5); f.src(getattr(S, 'track', S.edge)); f.c.fill()
        S.fill_bar(f, 6.1, top, 1.8, 59.5 - top, vc[0], vc[-1], vertical=True)
        f.frect(4, 31.25, 6, .5, getattr(S, 'tick', S.edge))
        img.paste(f, 13 + (i % 14) * 15, 164 + (i // 14) * 65)
    img.put(thumb(S, 11, 11), 0, 164); img.put(thumb(S, 11, 11, True), 0, 176)
    for pr in (0, 1):
        b = S.button(44, 12, pr, False, ('eq', 217, 18)); text(b, 22, 4.1, 'presets', S.btn_text_col(False), cap=3.8, anchor='center', track=.5, font=S.label_font); img.paste(b, 224, 164 + pr * 12)
    g = Cv(113, 19, P['lcd_bg'])
    for x in range(0, 113, 4): g.circle(x + .5, 9.5, .35, P['lcd_dim'] if P['lcd_bg'] == '#000000' else mix(P['lcd_fg'], P['lcd_bg'], .8))
    img.paste(g, 0, 294)
    for y in range(19): img.frect(115, 294 + y, 1, 1, vc[int(y / 18 * 15)])
    img.frect(0, 314, 113, 1, P['lcd_bg']); img.frect(0, 314, 113, .5, mix(P['lcd_fg'], P['lcd_bg'], .55))
    return img

def make_pledit(S, tb):
    P = S.P; img = Cv(280, 186, S.pl_fill(), alpha=True)
    for sel, y in ((True, 0), (False, 21)):
        img.paste(S.pl_top(25, sel), 0, y); img.paste(S.pl_top(100, sel, 'Playlist'), 26, y); img.paste(S.pl_top(25, sel), 127, y); img.paste(S.pl_top(25, sel), 153, y)
    img.paste(S.caption('x', False), 153 + 14, 3); img.paste(S.caption('x', True), 52, 42)
    l = Cv(12, 29, S.pl_fill()); l.frect(0, 0, .5, 29, S.edge); img.paste(l, 0, 42)
    r = Cv(20, 29, S.pl_fill()); r.frect(19.5, 0, .5, 29, S.edge); r.frect(5, 0, 9, 29, S.slot); r.frect(9.25, 0, .5, 29, getattr(S, 'track', S.edge)); img.paste(r, 31, 42)
    img.put(thumb(S, 8, 18), 52, 53); img.put(thumb(S, 8, 18, True), 61, 53)
    def bottom(w, kind):
        b = Cv(w, 38); S.pl_bottom_bg(b, w)
        if kind == 'l':
            for x, lab in ((14, 'add'), (43, 'rem'), (72, 'sel'), (101, 'misc')):
                bt = S.button(22, 18); text(bt, 11, 7, lab, S.btn_text_col(False), cap=3.8, anchor='center', track=.4, font=S.label_font); b.paste(bt, x, 8)
        if kind == 'r':
            S.lcd(b, 5, 8, 94, 10, 2)
            for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next', 'eject']):
                x = 2 + [0, 8, 18, 26, 34, 43][i]; GH.icon(b, k, x + 4, 26, P['lcd_fg'] if isinstance(S, Neon) else S.icon_col, .45)
            S.lcd(b, 65, 21, 28, 10, 2)
            bt = S.button(22, 18); text(bt, 11, 7, 'list', S.btn_text_col(False), cap=3.8, anchor='center', track=.4, font=S.label_font); b.paste(bt, 106, 8)
        return b
    img.paste(bottom(125, 'l'), 0, 72); img.paste(bottom(150, 'r'), 126, 72); img.paste(bottom(25, 'm'), 179, 0)
    return img


def sheets(S):
    P = S.P; tb = make_titlebar(S)
    hd = {'main': make_main(S), 'titlebar': tb, 'cbuttons': make_cbuttons(S), 'numbers': GH.make_numbers(P), 'text': GH.make_text(P),
          'playpaus': GH.make_playpaus(P), 'monoster': make_monoster(S), 'posbar': make_posbar(S), 'volume': make_volume(S),
          'balance': make_volume(S, True), 'shufrep': make_shufrep(S), 'eqmain': make_eqmain(S, tb), 'pledit': make_pledit(S, tb)}
    px = {'text': G1.make_text(P), 'numbers': G1.make_numbers(P), 'playpaus': G1.make_playpaus(P)}
    return hd, px


def write_wsz(P, hd, px, out, extra=None):
    """1x sheets (reduced from the HD art unless given), the HD sheets, colours and any extra files."""
    for n, cv in hd.items():
        if n not in px: px[n] = to_pil(cv).convert('RGBa').reduce(K).convert('RGBA') if cv.alpha else to_pil(cv).reduce(K)
    cols = [P['lcd_bg'], P['lcd_dim']] + P['vis'] + P['osc'] + [P['peak']]
    viscolor = '\r\n'.join('%d,%d,%d, // %d' % (*C(c), i) for i, c in enumerate(cols)) + '\r\n'
    pl = P['pl']; pledit = '[Text]\r\nNormal=%s\r\nCurrent=%s\r\nNormalBG=%s\r\nSelectedBG=%s\r\nFont=Arial\r\n' % (pl['normal'], pl['current'], pl['bg'], pl['sel'])
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, im in px.items():
            if im.mode == 'RGBA':  # see-through parts: a PNG for LMPlayer, and a flat BMP for other players
                buf = io.BytesIO(); im.save(buf, 'PNG'); z.writestr(n + '.png', buf.getvalue())
                flat = Image.new('RGBA', im.size, (0, 0, 0, 255)); flat.alpha_composite(im); im = flat.convert('RGB')
            z.writestr(n + '.bmp', G1.save_bmp(im))
        z.writestr('viscolor.txt', viscolor); z.writestr('pledit.txt', pledit)
        z.writestr('readme.txt', '%s\r\nAn original skin made for LMPlayer.\r\nFree to use, share and remix.\r\n' % P['name'])
        for n, cv in hd.items(): z.writestr('%s@4x.png' % n, cv.png(), compress_type=zipfile.ZIP_STORED)
        for n, data in (extra or {}).items(): z.writestr(n, data, compress_type=zipfile.ZIP_STORED if n.endswith('.png') else zipfile.ZIP_DEFLATED)


def build(P, out):
    if P['builder'] == 'blueneon':  # its own drawing code, kept in a separate process
        import subprocess; subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gen_blueneon.py'), out], check=True, stdout=subprocess.DEVNULL); return
    if P['builder'] == 'car':
        import gen_car; return gen_car.build(P, out)
    cls = {'neon': Neon, 'aero': Aero}[P['builder']]; P.update(cls.palette(P['name'], P['hue'], P.get('cat', '')))
    S = cls(P)
    hd, px = sheets(S); write_wsz(P, hd, px, out)
