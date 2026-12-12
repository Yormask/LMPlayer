#!/usr/bin/env python3
"""HD sprite sheets (@4x) for the built-in skins.

Same layout and palettes as gen_skins.py (which draws the 1x pixel-art sheets), but drawn with
anti-aliased shapes, smooth gradients, hairline bevels and a real font. LMPlayer uses them for its
smooth look; classic players just ignore the extra files.

    python3 tools/gen_hd.py skins      # regenerates every built-in .wsz with both versions
"""
import io, math, os, random, sys, zipfile
import cairocffi as cairo

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_skins as G1
from gen_skins import mix, lighten, darken, C, twidth, SKINS, ROW0, ROW1, ROW2, DIG, stops_at, star_list, wave_rows, swoosh_edges

K = 4            # HD factor
HAIR = 0.5       # hairline, in skin pixels (1 screen pixel at 2x)
EDGE = 1.0       # outline of buttons, in skin pixels
SANS = 'DejaVu Sans Condensed'
MONO = 'DejaVu Sans Mono'
CAP = 0.729      # cap height of the DejaVu faces, in em


def rgb(c):
    c = C(c); return (c[0] / 255, c[1] / 255, c[2] / 255)


class Cv:
    """A sprite sheet drawn in skin-pixel coordinates at K times the resolution."""
    def __init__(self, w, h, fill=None, alpha=False):
        self.w, self.h, self.alpha = w, h, alpha
        self.s = cairo.ImageSurface(cairo.FORMAT_ARGB32 if alpha else cairo.FORMAT_RGB24, w * K, h * K)
        self.c = cairo.Context(self.s); self.c.scale(K, K)
        fo = cairo.FontOptions(); fo.set_antialias(cairo.ANTIALIAS_GRAY); fo.set_hint_style(cairo.HINT_STYLE_NONE); fo.set_hint_metrics(cairo.HINT_METRICS_OFF)
        self.c.set_font_options(fo)
        if fill is not None: self.frect(0, 0, w, h, fill)

    def src(self, col, a=1.0): self.c.set_source_rgba(*rgb(col), a)
    def frect(self, x, y, w, h, col, a=1.0):
        self.c.rectangle(x, y, w, h); self.src(col, a); self.c.fill()
    def rect(self, x0, y0, x1, y1, col, a=1.0):  # inclusive corners, like PIL
        self.frect(x0, y0, x1 - x0 + 1, y1 - y0 + 1, col, a)
    def vgrad(self, box, c1, c2, a=1.0):
        x0, y0, x1, y1 = box; g = cairo.LinearGradient(0, y0, 0, y1 + 1)
        g.add_color_stop_rgba(0, *rgb(c1), a); g.add_color_stop_rgba(1, *rgb(c2), a)
        self.c.rectangle(x0, y0, x1 - x0 + 1, y1 - y0 + 1); self.c.set_source(g); self.c.fill()
    def hgrad(self, box, c1, c2):
        x0, y0, x1, y1 = box; g = cairo.LinearGradient(x0, 0, x1 + 1, 0)
        g.add_color_stop_rgb(0, *rgb(c1)); g.add_color_stop_rgb(1, *rgb(c2))
        self.c.rectangle(x0, y0, x1 - x0 + 1, y1 - y0 + 1); self.c.set_source(g); self.c.fill()
    def bevel(self, box, light, dark, t=HAIR):
        x0, y0, x1, y1 = box; X1, Y1 = x1 + 1, y1 + 1
        self.frect(x0, y0, X1 - x0, t, light); self.frect(x0, y0, t, Y1 - y0, light)
        self.frect(x0 + t, Y1 - t, X1 - x0 - t, t, dark); self.frect(X1 - t, y0 + t, t, Y1 - y0 - t, dark)
    def recess(self, box, P, fill=None):
        if fill is not None: self.rect(*box, fill)
        self.bevel(box, P['lo'], P['hi'])
    def rrect_path(self, x, y, w, h, r):
        c = self.c; r = max(0.01, min(r, w / 2, h / 2)); p = math.pi
        c.new_sub_path(); c.arc(x + w - r, y + r, r, -p / 2, 0); c.arc(x + w - r, y + h - r, r, 0, p / 2)
        c.arc(x + r, y + h - r, r, p / 2, p); c.arc(x + r, y + r, r, p, 1.5 * p); c.close_path()
    def poly_path(self, pts):
        self.c.move_to(*pts[0])
        for q in pts[1:]: self.c.line_to(*q)
        self.c.close_path()
    def poly(self, pts, col, a=1.0):
        self.poly_path(pts); self.src(col, a); self.c.fill()
    def circle(self, cx, cy, r, col, a=1.0):
        self.c.arc(cx, cy, r, 0, 2 * math.pi); self.src(col, a); self.c.fill()
    def line(self, pts, col, w=1.0, cap=cairo.LINE_CAP_ROUND, a=1.0):
        c = self.c; c.move_to(*pts[0])
        for q in pts[1:]: c.line_to(*q)
        c.set_line_width(w); c.set_line_cap(cap); c.set_line_join(cairo.LINE_JOIN_ROUND); self.src(col, a); c.stroke()
    def paste(self, o, x, y):
        c = self.c; c.save(); c.identity_matrix(); c.set_source_surface(o.s, x * K, y * K)
        c.rectangle(x * K, y * K, o.w * K, o.h * K); c.fill(); c.restore()
    def put(self, o, x, y):  # replace the area with o, see-through parts included
        c = self.c; c.save(); c.identity_matrix(); c.set_operator(cairo.OPERATOR_SOURCE); c.set_source_surface(o.s, x * K, y * K)
        c.rectangle(x * K, y * K, o.w * K, o.h * K); c.fill(); c.restore()
    def crop(self, x0, y0, x1, y1):
        n = Cv(x1 - x0, y1 - y0); n.paste(self, -x0, -y0); return n
    def getpixel(self, x, y):
        self.s.flush(); d = self.s.get_data(); i = int((y + .5) * K) * self.s.get_stride() + int((x + .5) * K) * 4
        b = bytes(d[i:i + 3]); return (b[2], b[1], b[0])
    def text(self, x, y, s, col, box=None, font=SANS, cap=5.0, track=0.0, a=1.0, lower=False):
        """Text where gen_skins.ptext puts its 4x5 letters: top-left (x, y), centred in box (default: the pixel text's width).
        lower: keep lowercase, in a lighter weight (for the Lowercase skin)."""
        target_w = twidth(s.upper()); s = s.lower() if lower else s.upper(); c = self.c
        c.select_font_face('DejaVu Sans' if lower else font, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL if lower else cairo.FONT_WEIGHT_BOLD)
        c.set_font_size((cap * 1.25 if lower else cap) / CAP)
        adv = [c.text_extents(ch)[4] for ch in s]
        total = sum(adv) + track * (len(s) - 1)
        target = target_w if box is None else box
        if lower: y += cap * .25
        sx = min(1.0, (target + .8) / total) if total > 0 else 1.0
        c.save(); c.translate(x + (target - total * sx) / 2, y + cap); c.scale(sx, 1); self.src(col, a)
        px = 0.0
        for ch, w in zip(s, adv):
            c.move_to(px, 0); c.show_text(ch); px += w + track
        c.restore()
    def png(self):
        b = io.BytesIO(); self.s.write_to_png(b); return b.getvalue()


# ---------- surfaces ----------
def body(P, w, h, oy=0, total=116):
    img = Cv(w, h); c = img.c; st = P.get('body', 'plain'); f0, f1 = C(P['frame'][0]), C(P['frame'][1])
    stops = P.get('frame_stops') or [(0, f0), (1, f1)]
    def grad(light=0.0):
        g = cairo.LinearGradient(0, -oy + .5, 0, total - 1 - oy + .5)
        for pos, col in stops: g.add_color_stop_rgb(pos, *rgb(lighten(col, light) if light else col))
        return g
    c.rectangle(0, 0, w, h); c.set_source(grad()); c.fill()
    if st == 'gloss':
        yb = math.ceil(total * .45) - oy
        if yb > 0: c.rectangle(0, 0, w, min(h, yb)); c.set_source(grad(.18)); c.fill()
    if st in ('pinstripe', 'scan'):
        a = .05 if st == 'pinstripe' else .12
        for y in range(h):
            if (y + oy) % 2: img.frect(0, y, w, 1, (0, 0, 0), a)
    if st == 'metal':  # brushed: a streak per screen row
        rnd = random.Random(7 + oy)
        for yy in range(h * K):
            j = rnd.uniform(-.05, .05) + rnd.uniform(-.015, .015)
            img.frect(0, yy / K, w, 1 / K, (255, 255, 255) if j > 0 else (0, 0, 0), abs(j))
    if st == 'grid':
        gc = lighten(f0, .09) if P.get('grid') is None else C(P['grid'])
        for x in range(0, w, 8): img.frect(x, 0, HAIR, h, gc)
        for y in range(-(oy % 8), h, 8): img.frect(0, y, w, HAIR, gc)
    if st in ('hazard', 'stripes'):
        period, band = (8, 4) if st == 'hazard' else (18, 6)
        top = (total - 7 - oy) if st == 'hazard' else 0
        if top < h:
            c.save(); c.rectangle(0, max(0, top), w, h - max(0, top)); c.clip()
            for m in range(-2, (w + h + oy) // period + 3):
                a = period * m - oy
                pts = [(a + 1, 0), (a + 1 + band, 0), (a + band - h, h + 1), (a - h, h + 1)]
                if st == 'hazard': img.poly(pts, P.get('hazard', '#000000'))
                elif P.get('stripe_dark'): img.poly(pts, (0, 0, 0), .035)
                else: img.poly(pts, (255, 255, 255), .07)
            c.restore()
    if st == 'stars':
        for x, y, col, big in star_list(w, h, oy):
            if big:
                img.line([(x - 1.3, y + .5), (x + 2.3, y + .5)], col, .35); img.line([(x + .5, y - 1.3), (x + .5, y + 2.3)], col, .35)
            img.circle(x + .5, y + .5, .55 if big else .4, col)
    return img


def deco(img, P):
    """Decorations over the full-window backgrounds (main and equalizer), same geometry as the pixel version."""
    d = P.get('deco'); c = img.c; w, h = img.w, img.h
    if d == 'waves':
        xs = [i / 4 for i in range(w * 4 + 1)]
        for k in range(3):
            top = [(x, wave_rows(x)[k][0] - wave_rows(x)[k][1]) for x in xs]; bot = [(x, wave_rows(x)[k][0] + wave_rows(x)[k][1] + 1) for x in xs]
            img.poly(top + bot[::-1], (255, 255, 255), .10 if k == 0 else .07)
            for edge in (top, bot): img.line(edge, (255, 255, 255), .5, cairo.LINE_CAP_BUTT, .45)
    elif d == 'swoosh':
        xs = [i / 2 for i in range(w * 2 + 1)]
        top = [(x, swoosh_edges(x)[0]) for x in xs]; bot = [(x, swoosh_edges(x)[1] + 1) for x in xs]
        g = cairo.LinearGradient(0, 0, w, 0); g.add_color_stop_rgba(0, *rgb(P['acc'][0]), .75); g.add_color_stop_rgba(1, *rgb(P['acc'][1]), .75)
        img.poly_path(top + bot[::-1]); c.set_source(g); c.fill()
    elif d == 'aurora':
        for (bx, by, r, col, a) in P['aurora']:
            g = cairo.RadialGradient(bx + .5, by + .5, 0, bx + .5, by + .5, r)
            for k in range(9): t = k / 8; g.add_color_stop_rgba(t, *rgb(col), a * (1 - t) ** 2)
            c.rectangle(0, 0, w, h); c.set_source(g); c.fill()


def body_color(P, y, total=116):
    return mix(P['frame'][0], P['frame'][1], y / max(1, total - 1))


def button(P, w, h, pressed=False, on=False):
    img = Cv(w, h); c = img.c; b0, b1 = P['btn']; shape = P.get('shape', 'bevel')
    if on and P.get('btn_on'): b0, b1 = P['btn_on']
    if pressed: b0, b1 = darken(b1, .08), darken(b0, .15)
    img.paste(body(P, w, h, 88), 0, 0)
    if shape == 'outline':
        r = min(w, h) / 2
        if on or pressed:
            g = cairo.LinearGradient(0, 0, w, 0) if on else cairo.LinearGradient(0, 0, 0, h)
            g.add_color_stop_rgb(0, *rgb(b0)); g.add_color_stop_rgb(1, *rgb(b1)); img.rrect_path(0, 0, w, h, r); c.set_source(g); c.fill()
        img.rrect_path(.5, .5, w - 1, h - 1, r - .5); c.set_line_width(EDGE); img.src(P['btn_edge']); c.stroke()
        return img
    if shape in ('flat', 'pill'):
        img.rrect_path(0, 0, w, h, 4 if shape == 'flat' else min(w, h) / 2); img.src(b1 if pressed else b0); c.fill()
        return img
    if shape == 'cut':
        k = min(5, h // 3); pts = [(k, 0), (w, 0), (w, h - k), (w - k, h), (0, h), (0, k)]
        c.save(); img.poly_path(pts); c.clip()
        img.vgrad((0, 0, w - 1, h - 1), b0, b1)
        img.poly_path(pts); c.set_line_width(EDGE * 2); img.src(P['btn_edge'] if not pressed else P['btn_fg']); c.stroke()
        c.restore()
        return img
    if shape == 'bevel':
        img.vgrad((0, 0, w - 1, h - 1), b0, b1)
        if pressed: img.bevel((0, 0, w - 1, h - 1), P['btn_edge'], lighten(b1, .3), EDGE)
        else: img.bevel((0, 0, w - 1, h - 1), lighten(b0, .5), P['btn_edge'], EDGE)
        return img
    r = 3 if shape == 'round' else min(h, w) / 2
    c.save(); img.rrect_path(0, 0, w, h, r); c.clip()
    img.vgrad((0, 0, w - 1, h - 1), b0, b1)
    if shape == 'gel' and not pressed:
        c.save(); img.rrect_path(2, 1, w - 4, h // 2, max(1, r - 2)); c.clip()
        img.vgrad((0, 1, w - 1, h // 2), lighten(b0, .6), lighten(b0, .15), 200 / 255); c.restore()
    c.restore()
    img.rrect_path(HAIR / 2, HAIR / 2, w - HAIR, h - HAIR, r - HAIR / 2); c.set_line_width(HAIR); img.src(P['btn_edge']); c.stroke()
    return img


def icon(img, kind, X, Y, col, s=1.0):
    """Transport symbols centred on (X, Y)."""
    def P_(pts): return [(X + px * s, Y + py * s) for px, py in pts]
    def R(x0, y0, x1, y1): img.poly(P_([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]), col)
    if kind == 'play': img.poly(P_([(-3.5, -4.5), (-3.5, 4.5), (4.5, 0)]), col)
    elif kind == 'pause': R(-3.5, -4.5, -1.5, 4.5); R(.5, -4.5, 2.5, 4.5)
    elif kind == 'stop': R(-3.5, -3.5, 3.5, 3.5)
    elif kind == 'prev': R(-4.5, -4.5, -2.5, 4.5); img.poly(P_([(4.5, -4.5), (4.5, 4.5), (-2, 0)]), col)
    elif kind == 'next': R(2.5, -4.5, 4.5, 4.5); img.poly(P_([(-4.5, -4.5), (-4.5, 4.5), (2, 0)]), col)
    elif kind == 'eject': img.poly(P_([(-4.5, 1.5), (4.5, 1.5), (0, -4.5)]), col); R(-4.5, 2.5, 4.5, 4.5)


# ---------- sprite sheets (same layout as gen_skins.py) ----------
def title_bar(P, sel, label):
        t = Cv(275, 14); st = P.get('title_style', 'gradient'); t0, t1 = P['title']; low = P.get('lower', False)
        if not sel: t0, t1 = mix(t0, P['frame'][0], .55), mix(t1, P['frame'][0], .55)
        if st == 'hgrad':
            hs = P['title_hstops']; g = cairo.LinearGradient(0, 0, 275, 0)
            for i, col in enumerate(hs): g.add_color_stop_rgb(i / max(1, len(hs) - 1), *rgb(col if sel else mix(col, P['frame'][0], .55)))
            t.c.rectangle(0, 0, 275, 14); t.c.set_source(g); t.c.fill()
            t.vgrad((0, 0, 274, 6), (255, 255, 255), (255, 255, 255), .18 if sel else .08)
        elif st == 'ribbed':
            t.paste(body(P, 275, 14), 0, 0)
            for y in range(3, 12, 2): t.frect(6, y, 263, .5, t0); t.frect(6, y + .5, 263, .5, mix(t0, t1, .5)); t.frect(6, y + 1, 263, 1, t1)
        elif st == 'gloss':
            t.vgrad((0, 0, 274, 13), t0, t1); t.vgrad((0, 0, 274, 5), lighten(t0, .3), lighten(t0, .2))
        elif st == 'flat':
            t.frect(0, 0, 275, 14, t0)
        elif st == 'minimal':
            t.frect(0, 0, 275, 14, t0); t.frect(0, 13, 275, 1, P['acc'][1] if sel else t1)
        elif st == 'glitch':
            t.frect(0, 0, 275, 14, t0)
            for i in range(5): t.poly([(200 + i * 9, 14), (205.5 + i * 9, 1), (209.5 + i * 9, 1), (204 + i * 9, 14)], t1)
            t.frect(0, 12, 61, 2, P['acc'][1]); t.frect(30, 0, 61, 1, P['acc'][0])
        else:
            t.vgrad((0, 0, 274, 13), lighten(t0, .25), t0); t.vgrad((0, 4, 274, 13), t0, t1)
        tw = twidth(label); x = (275 - tw) // 2
        if st == 'ribbed': t.rect(x - 4, 2, x + tw + 3, 12, body_color(P, 7, 116))
        fg = P['title_fg'] if sel else mix(P['title_fg'], t0, .45)
        if st == 'glitch' and sel:
            t.text(x - 1, 4.5, label, P.get('glitch_a', '#00f0ff'), track=.5); t.text(x + 1, 4.5, label, P.get('glitch_b', '#ff2bd6'), track=.5)
        if P.get('title_shadow'): t.text(x + .5, 5, label, P['title_shadow'], track=.5, lower=low)
        t.text(x, 4.5, label, fg, track=.5, lower=low)
        return t
def make_titlebar(P):
    img = Cv(344, 87, (0, 0, 0))
    def bar(sel, label): return title_bar(P, sel, label)
    lab = P.get('title_text', 'LMPLAYER')
    sel, uns = bar(True, lab), bar(False, lab)
    for y in (0, 29, 57): img.paste(sel, 27, y)
    for y in (15, 42, 72): img.paste(uns, 27, y)
    def tb(x, y, glyph, pressed):
        b = Cv(9, 9); bb = P['tbtn']
        b.vgrad((0, 0, 8, 8), bb[1] if pressed else bb[0], bb[0] if pressed else bb[1])
        b.c.rectangle(HAIR / 2, HAIR / 2, 9 - HAIR, 9 - HAIR); b.c.set_line_width(HAIR); b.src(P['btn_edge']); b.c.stroke()
        col = P['tbtn_fg']
        if glyph == 'x': b.line([(2.6, 2.6), (6.4, 6.4)], col, 1.1); b.line([(6.4, 2.6), (2.6, 6.4)], col, 1.1)
        elif glyph == '_': b.line([(2.6, 6.3), (6.4, 6.3)], col, 1.1)
        elif glyph == 'o': b.c.rectangle(3, 3, 3, 3); b.c.set_line_width(.9); b.src(col); b.c.stroke()
        elif glyph == '^': b.line([(2.6, 6.3), (6.4, 6.3)], col, 1.0); b.line([(2.6, 3.3), (6.4, 3.3)], col, 1.0)
        img.paste(b, x, y)
    tb(0, 0, 'o', False); tb(0, 9, 'o', True); tb(9, 0, '_', False); tb(9, 9, '_', True)
    tb(18, 0, 'x', False); tb(18, 9, 'x', True); tb(0, 18, '^', False); tb(9, 18, '^', True)
    cl = body(P, 8, 43, 22); cl.recess((0, 0, 7, 42), P)
    for i, ch in enumerate('OAIDV'): cl.text(1.5, 3 + i * 8, ch, P.get('label_c', P['label']), box=5, cap=4.6)
    img.paste(cl, 304, 0); img.paste(cl, 312, 0)
    return img


def make_main(P):
    img = body(P, 275, 116); deco(img, P)
    img.bevel((0, 0, 274, 115), P['hi'], P['lo'], EDGE)
    img.recess((20, 22, 104, 62), P, P['lcd_bg'])
    img.circle(73, 31, .95, P['lcd_fg']); img.circle(73, 36, .95, P['lcd_fg'])
    img.recess((108, 23, 266, 36), P, P['lcd_bg'])
    img.recess((108, 40, 127, 50), P, P['lcd_bg']); img.recess((153, 40, 168, 50), P, P['lcd_bg'])
    lc = P.get('label_c', P['label'])
    img.text(130, 43, 'KBPS', lc); img.text(171, 43, 'KHZ', lc)
    lg = P['acc']
    img.circle(260, 98, 6, P['lo']); img.circle(260, 98, 6 - HAIR, lg[0]); img.circle(260, 98, 3, lg[1]); img.circle(260, 98, .7, P['lo'])
    if P.get('tag'): img.text(250 - twidth(P['tag']), 108, P['tag'], mix(lc, P['frame'][1], .45), lower=P.get('lower', False))
    return img


def make_cbuttons(P):
    img = Cv(136, 36)
    for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next']):
        w = 22 if k == 'next' else 23
        for pr in (0, 1):
            b = button(P, w, 18, pr); icon(b, k, w // 2 + pr + .5, 9 + pr + .5, P['btn_fg']); img.paste(b, i * 23, pr * 18)
    for pr in (0, 1):
        b = button(P, 22, 16, pr); icon(b, 'eject', 11 + pr + .5, 8 + pr + .5, P['btn_fg']); img.paste(b, 114, pr * 16)
    return img


def seg_polys(x0):
    """Seven-segment shapes in a 9x13 cell, with pointed ends and small gaps."""
    t = .8  # half thickness
    def hseg(y): return [(x0 + 1.4, y), (x0 + 1.4 + t, y - t), (x0 + 7.6 - t, y - t), (x0 + 7.6, y), (x0 + 7.6 - t, y + t), (x0 + 1.4 + t, y + t)]
    def vseg(x, y0, y1): return [(x, y0), (x + t, y0 + t), (x + t, y1 - t), (x, y1), (x - t, y1 - t), (x - t, y0 + t)]
    return {'a': hseg(1.0), 'g': hseg(6.5), 'd': hseg(12.0), 'f': vseg(x0 + 1.0, 1.4, 6.1), 'b': vseg(x0 + 8.0, 1.4, 6.1),
            'e': vseg(x0 + 1.0, 6.9, 11.6), 'c': vseg(x0 + 8.0, 6.9, 11.6)}


def make_numbers(P):
    img = Cv(108, 13, P['lcd_bg'])
    for n in range(11):
        lit = DIG[n] if n < 10 else ''
        for s, pts in seg_polys(n * 9).items(): img.poly(pts, P['lcd_fg'] if s in lit else P['lcd_dim'])
    return img


def make_text(P):
    """The 5x6 letter cells used by the small displays. Each letter is clipped to its own cell, and letters
    that would not fit (accents above capitals: Å Ö Ä) are scaled down, so nothing reaches into a neighbour."""
    img = Cv(155, 18, P['lcd_bg']); c = img.c
    for r, row in enumerate((ROW0, ROW1, ROW2)):
        for i, ch in enumerate(row):
            x0, y0 = i * 5, r * 6; base = y0 + 4.9
            c.save(); c.rectangle(x0, y0, 5, 6); c.clip()
            c.select_font_face(MONO, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(4.8 / CAP)
            xb, yb, w, h, xa, _ = c.text_extents(ch)
            sc = 1.0
            if yb < -4.75: sc = min(sc, 4.75 / -yb)          # ink above the cell top
            if yb + h > 1.0: sc = min(sc, 1.0 / (yb + h))     # ink below the cell bottom
            if xa * sc > 4.6: sc = min(sc, 4.6 / xa)
            c.translate(x0 - .2 + (4.4 - xa * sc) / 2, base); c.scale(sc, sc)
            img.src(P['lcd_fg']); c.move_to(0, 0); c.show_text(ch)
            c.restore()
    return img


def make_playpaus(P):
    img = Cv(42, 9, P['lcd_bg']); f = P['lcd_fg']
    img.poly([(2, 1), (2, 8), (7, 4.5)], f)
    img.frect(9.8, 1, 2, 7, f); img.frect(13.8, 1, 2, 7, f)
    img.frect(19.5, 1.5, 6, 6, f)
    img.frect(37, 1, 1, 7, P['lcd_dim']); img.frect(40, 1, 1, 7, f)
    return img


def make_monoster(P):
    img = Cv(58, 24); lc = P.get('label_c', P['label'])
    for row, lit in ((0, True), (12, False)):
        col = P['acc'][1] if lit else mix(lc, P['frame'][1], .6)
        s = body(P, 29, 12, 41); s.text(0, 4, 'STEREO', col); img.paste(s, 0, row)
        m = body(P, 27, 12, 41); m.text(4, 4, 'MONO', col); img.paste(m, 29, row)
    return img


def thumb(P, w, h, pressed=False):
    t = Cv(w, h); a, b = P['thumb']; c = t.c
    if pressed: a, b = darken(b, .1), darken(a, .1)
    if P.get('thumb_style') == 'pill':
        t.paste(body(P, w, h, 60), 0, 0); c.save(); t.rrect_path(0, 0, w, h, min(w, h) / 2); c.clip(); t.vgrad((0, 0, w - 1, h - 1), a, b); c.restore()
        return t
    t.vgrad((0, 0, w - 1, h - 1), a, b)
    c.rectangle(HAIR / 2, HAIR / 2, w - HAIR, h - HAIR); c.set_line_width(HAIR); t.src(P['btn_edge']); c.stroke()
    g = darken(b, .35)
    for k in (-2, 0, 2): t.frect(w // 2 + k, 2, HAIR, h - 4, g)
    return t


def make_posbar(P):
    img = Cv(307, 10); img.paste(body(P, 248, 10, 72), 0, 0)
    img.recess((0, 3, 247, 6), P, P['lcd_bg'])
    img.paste(thumb(P, 29, 10), 248, 0); img.paste(thumb(P, 29, 10, True), 278, 0)
    return img


def make_volume(P, bal=False):
    img = Cv(68, 433, P['frame'][1])
    for i in range(28):
        f = body(P, 68, 15, 57); t = i / 27
        if bal:
            f.recess((9, 4, 46, 8), P, P['lcd_bg']); w = t * 18
            if w > .1: f.frect(28 - w, 5, 2 * w, 3, mix(P['acc'][0], P['acc'][1], t))
            f.frect(27.5, 3, HAIR, 7, P['hi'])
        else:
            f.recess((0, 4, 67, 8), P, P['lcd_bg']); w = t * 66
            if w > .1: f.hgrad((1, 5, w, 7), P['acc'][0], mix(P['acc'][0], P['acc'][1], t))
        img.paste(f, 0, i * 15)
    img.paste(thumb(P, 14, 11), 15, 422); img.paste(thumb(P, 14, 11, True), 0, 422)
    return img


def led_button(P, w, h, label, on, pressed):
    b = button(P, w, h, pressed, on)
    lc = P['acc'][1] if on else darken(P['btn'][1], .25)
    b.rrect_path(3, h / 2 - 1.5, 3, 3, .8); b.src(lc); b.c.fill()
    if on: b.circle(4.5, h / 2, 2.6, lc, .25)
    b.text(8 + (1 if pressed else 0), (h - 5) // 2 + (1 if pressed else 0), label, P['btn_fg'])
    return b


def make_shufrep(P):
    img = Cv(92, 85)
    for r, (on, pr) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
        img.paste(led_button(P, 28, 15, 'REP', on, pr), 0, r * 15); img.paste(led_button(P, 47, 15, 'SHUFFLE', on, pr), 28, r * 15)
    for x, lab in ((0, 'EQ'), (23, 'PL')):
        img.paste(led_button(P, 23, 12, lab, 0, 0), x, 61); img.paste(led_button(P, 23, 12, lab, 1, 0), x, 73)
        img.paste(led_button(P, 23, 12, lab, 0, 1), x + 46, 61); img.paste(led_button(P, 23, 12, lab, 1, 1), x + 46, 73)
    return img


def make_eqmain(P, tb):
    img = Cv(275, 315, P['frame'][1])
    bg = body(P, 275, 116); deco(bg, P); bg.bevel((0, 0, 274, 115), P['hi'], P['lo'], EDGE); lc = P.get('label_c', P['label'])
    bg.recess((85, 16, 199, 36), P, P['lcd_bg'])
    for x in [21] + [78 + 18 * i for i in range(10)]: bg.recess((x - 1, 37, x + 14, 101), P)
    bg.text(15, 105, 'PREAMP', lc)
    for i, lab in enumerate(['60', '170', '310', '600', '1K', '3K', '6K', '12K', '14K', '16K']): bg.text(78 + 18 * i + 7 - twidth(lab) // 2, 105, lab, lc)
    bg.text(42, 39, '+12DB', lc); bg.text(47, 67, '+0DB', lc); bg.text(42, 95, '-12DB', lc)
    img.paste(bg, 0, 0)
    lab = P.get('eq_label', 'EQUALIZER')
    t = tb.crop(27, 0, 302, 14); u = tb.crop(27, 15, 302, 29)
    if P.get('title_style') == 'hgrad': t, u = title_bar(P, True, lab), title_bar(P, False, lab)
    else:
        for im, sel in ((t, True), (u, False)):
            cx = (275 - twidth(P.get('title_text', 'LMPLAYER'))) // 2; im.rect(cx - 3, 3, 275 - cx + 2, 10, im.getpixel(2, 7))
            im.text((275 - twidth(lab)) // 2, 4.5, lab, P['title_fg'] if sel else mix(P['title_fg'], P['title'][0], .45), track=.5, lower=P.get('lower', False))
    img.paste(t, 0, 134); img.paste(u, 0, 149)
    img.paste(tb.crop(18, 0, 27, 9), 0, 116); img.paste(tb.crop(18, 9, 27, 18), 0, 125)
    for (x, on, pr) in ((10, 0, 0), (128, 0, 1), (69, 1, 0), (187, 1, 1)): img.paste(led_button(P, 26, 12, 'ON', on, pr), x, 119)
    for (x, on, pr) in ((36, 0, 0), (95, 1, 0), (154, 0, 1), (213, 1, 1)): img.paste(led_button(P, 32, 12, 'AUTO', on, pr), x, 119)
    vc = P['vis']
    for i in range(28):
        f = Cv(14, 63, P['lcd_bg']); t = i / 27; top = (1 - t) * 56 + 3
        f.rrect_path(5, 2, 4, 59, 1); f.src(P['lcd_dim']); f.c.fill()
        f.c.save(); f.rrect_path(5, top, 4, 61 - top, 1); f.c.clip()
        g = cairo.LinearGradient(0, 2, 0, 61)
        for k, col in enumerate(vc): g.add_color_stop_rgb(k / (len(vc) - 1), *rgb(col))
        f.c.rectangle(5, top, 4, 61 - top); f.c.set_source(g); f.c.fill(); f.c.restore()
        f.frect(3, 31, 8, HAIR, P['lcd_fg'])
        img.paste(f, 13 + (i % 14) * 15, 164 + (i // 14) * 65)
    img.paste(thumb(P, 11, 11), 0, 164); img.paste(thumb(P, 11, 11, True), 0, 176)
    for pr in (0, 1):
        b = button(P, 44, 12, pr); b.text((44 - twidth('PRESETS')) // 2 + pr, 4 + pr, 'PRESETS', P['btn_fg']); img.paste(b, 224, 164 + pr * 12)
    g = Cv(113, 19, P['lcd_bg'])
    for x in range(0, 113, 4): g.circle(x + .5, 9.5, .45, P['lcd_dim'])
    img.paste(g, 0, 294)
    for y in range(19): img.frect(115, 294 + y, 1, 1, P['vis'][int(y / 18 * 15)])
    img.frect(0, 314, 113, 1, P['lcd_bg']); img.frect(0, 314, 113, HAIR, P['lcd_dim'])
    return img


def make_pledit(P, tb):
    img = Cv(280, 186, P['frame'][1])
    def top(w, sel, kind):
        t = Cv(w, 20); t0, t1 = P['title']
        if not sel: t0, t1 = mix(t0, P['frame'][0], .55), mix(t1, P['frame'][0], .55)
        t.paste(body(P, w, 20), 0, 0)
        if P.get('title_style') == 'ribbed':
            for y in range(6, 15, 2): t.frect(0, y, w, .5, t0); t.frect(0, y + .5, w, .5, mix(t0, t1, .5)); t.frect(0, y + 1, w, 1, t1)
        else:
            t.vgrad((0, 3, w - 1, 16), lighten(t0, .2), t1)
        t.frect(0, 0, w, HAIR, P['hi']); t.frect(0, 20 - HAIR, w, HAIR, P['lo'])
        if kind == 'l': t.frect(0, 0, HAIR, 20, P['hi'])
        if kind == 'r': t.frect(w - HAIR, 0, HAIR, 20, P['lo'])
        if kind == 'title':
            lab = P.get('pl_label', 'PLAYLIST'); tw = twidth(lab); x = (w - tw) // 2
            t.rect(x - 4, 5, x + tw + 3, 15, body_color(P, 10, 116) if P.get('title_style') == 'ribbed' else t0)
            t.text(x, 8, lab, P['title_fg'] if P.get('title_style') != 'ribbed' else P.get('label_c', P['label']), track=.4, lower=P.get('lower', False))
        return t
    for sel, y in ((True, 0), (False, 21)):
        img.paste(top(25, sel, 'l'), 0, y); img.paste(top(100, sel, 'title'), 26, y); img.paste(top(25, sel, 'm'), 127, y); img.paste(top(25, sel, 'r'), 153, y)
    img.paste(tb.crop(18, 0, 27, 9), 153 + 14, 3); img.paste(tb.crop(18, 9, 27, 18), 52, 42)
    l = body(P, 12, 29, 40, 232); l.frect(0, 0, HAIR, 29, P['hi']); l.frect(12 - HAIR, 0, HAIR, 29, P['lo']); img.paste(l, 0, 42)
    r = body(P, 20, 29, 40, 232); r.frect(0, 0, HAIR, 29, P['hi']); r.frect(20 - HAIR, 0, HAIR, 29, P['lo']); r.frect(5, 0, 9, 29, P['lcd_bg']); img.paste(r, 31, 42)
    img.paste(thumb(P, 8, 18), 52, 53); img.paste(thumb(P, 8, 18, True), 61, 53)
    def bottom(w, kind):
        b = body(P, w, 38, 194, 232)
        b.frect(0, 0, w, HAIR, P['hi']); b.frect(0, 38 - HAIR, w, HAIR, P['lo'])
        if kind == 'l':
            b.frect(0, 0, HAIR, 38, P['hi'])
            for x, lab in ((14, 'ADD'), (43, 'REM'), (72, 'SEL'), (101, 'MISC')):
                bt = button(P, 22, 18); bt.text((22 - twidth(lab)) // 2, 7, lab, P['btn_fg']); b.paste(bt, x, 8)
        if kind == 'r':
            b.frect(w - HAIR, 0, HAIR, 38, P['lo'])
            b.recess((5, 8, 98, 17), P, P['lcd_bg'])
            for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next', 'eject']):
                x = 2 + [0, 8, 18, 26, 34, 43][i]; b.frect(x, 22, 8, 8, P['lcd_bg']); icon(b, k, x + 4, 26, P['lcd_fg'], .5)
            b.recess((65, 21, 92, 30), P, P['lcd_bg'])
            bt = button(P, 22, 18); bt.text((22 - twidth('LIST')) // 2, 7, 'LIST', P['btn_fg']); b.paste(bt, 106, 8)
        return b
    img.paste(bottom(125, 'l'), 0, 72); img.paste(bottom(150, 'r'), 126, 72); img.paste(bottom(25, 'm'), 179, 0)
    return img


def hd_sheets(P):
    tb = make_titlebar(P)
    return {'main': make_main(P), 'titlebar': tb, 'cbuttons': make_cbuttons(P), 'numbers': make_numbers(P), 'text': make_text(P),
            'playpaus': make_playpaus(P), 'monoster': make_monoster(P), 'posbar': make_posbar(P), 'volume': make_volume(P),
            'balance': make_volume(P, True), 'shufrep': make_shufrep(P), 'eqmain': make_eqmain(P, tb), 'pledit': make_pledit(P, tb)}


def build(P, out):
    G1.build(P, out)  # the 1x pixel-art sheets
    with zipfile.ZipFile(out, 'a', zipfile.ZIP_STORED) as z:
        for n, cv in hd_sheets(P).items(): z.writestr('%s@4x.png' % n, cv.png())


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'skins'
    only = sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    for P in SKINS:
        if only and P['name'] not in only: continue
        P.setdefault('label', '#ffffff')
        path = os.path.join(out, P['name'] + '.wsz')
        if P.get('builder'): import gen_modern; gen_modern.build(P, path)
        else: build(P, path)
        print('%-16s %6.0f KB' % (P['name'], os.path.getsize(path) / 1024))
