#!/usr/bin/env python3
"""Blue Neon: the first of the Neon skins (Pink, Green and Red Neon are drawn by gen_modern.py).

Modern look: black background with sweeping blue light streaks, see-through glass buttons, thin Inter
lettering, dark rounded panels for the displays and sliders. Drawn at 4x with cairo (smooth look); the
pixel-look sheets are the same art reduced to 1x, with the classic pixel font for the small displays.
    python3 gen_blueneon.py OUT.wsz
It replaces some of gen_hd's drawing functions while it runs, so gen_modern.build runs it as its own process.
"""
import io, math, os, random, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from PIL import Image
import gen_skins as G1
import gen_hd as GH
from gen_skins import ramp, mix, lighten, C, twidth
from gen_hd import Cv, rgb, K

P = dict(
    name='Blue Neon', body='plain', frame=('#060910', '#000000'), hi='#10306a', lo='#000000',
    title_style='flat', title=('#000000', '#000000'), title_fg='#d6ebff', label='#86b9e8', label_c='#86b9e8',
    lcd_bg='#000000', lcd_fg='#74d8ff', lcd_dim='#08152a',
    btn=('#000000', '#000000'), btn_on=('#0b2f80', '#0e5ad0'), btn_fg='#e8f6ff', btn_edge='#2a7cff', shape='glass',
    acc=('#1e5bff', '#3fd2ff'), thumb=('#ffffff', '#8fd8ff'), tbtn=('#000000', '#000000'), tbtn_fg='#8fb8e0',
    vis=ramp('#eafaff', '#3cc8ff', '#1846ff'), osc=['#7fe0ff'] * 5, peak='#ffffff',
    pl=dict(normal='#86b9e8', current='#eafaff', bg='#000000', sel='#0a2550'), tag='',
)
PANEL = '#03060d'                       # dark rounded panels (displays, sliders)
EDGE = '#14396f'                        # their hairline edge
GLASS_EDGE = (0.30, 0.56, 1.0)          # glass button edge (blue)
LIGHT = '#bfe7ff'                       # the bright core of the light streaks
TITLE_FONT, LABEL_FONT = 'Inter Light', 'Inter Medium'


# ---------- the light streaks ----------
def streaks(img, seed, glow_at=(250, 52)):
    """Sweeping light trails from the lower middle to the top right, like long-exposure light painting."""
    c = img.c; rnd = random.Random(seed); c.save(); c.set_operator(cairo.OPERATOR_ADD)
    gx, gy = glow_at; g = cairo.RadialGradient(gx, gy, 0, gx, gy, 120)
    g.add_color_stop_rgba(0, .06, .22, .85, .30); g.add_color_stop_rgba(.5, .03, .10, .45, .10); g.add_color_stop_rgba(1, 0, 0, 0, 0)
    c.rectangle(0, 0, img.w, img.h); c.set_source(g); c.fill()
    for i in range(16):
        d = rnd.uniform(-1, 1)
        p0 = (145 + 45 * d + rnd.uniform(-12, 12), 140)
        p3 = (288 + 14 * d + rnd.uniform(-6, 30), -25)
        p1 = (p0[0] + 72 + 22 * rnd.uniform(-1, 1), 112 - 12 * d)
        p2 = (p3[0] - 18 + 12 * rnd.uniform(-1, 1), 46 + 16 * rnd.uniform(-1, 1))
        bright = rnd.uniform(.3, 1.0) ** 1.3; hue = rnd.random() ** 1.8
        base = mix('#1238ff', '#5cc8ff', hue)
        for w, a, col in ((5.0, .035, base), (2.6, .07, base), (1.2, .18, mix(base, LIGHT, .4)), (.38, .85, mix(base, '#ffffff', .65))):
            lg = cairo.LinearGradient(*p0, *p3)
            for t, k in ((0, 0), (.3, .55), (.55, 1), (.8, .85), (1, .25)): lg.add_color_stop_rgba(t, *rgb(col), a * bright * k)
            c.move_to(*p0); c.curve_to(*p1, *p2, *p3); c.set_line_width(w); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_source(lg); c.stroke()
    c.restore()

def window_bg(seed, glow_at=(250, 52)):
    img = Cv(275, 116); img.vgrad((0, 0, 274, 115), '#05080f', '#000000'); streaks(img, seed, glow_at)
    img.c.rectangle(.25, .25, 274.5, 115.5); img.c.set_line_width(.5); img.src(EDGE); img.c.stroke()
    return img
MAIN_BG = window_bg(3)
EQ_BG = window_bg(11, (60, 60))


# ---------- type ----------
def mtext(img, x, y, s, col, cap=4.2, font=LABEL_FONT, track=.6, anchor='left', glow=False, a=1.0):
    """Upper-case text with letter spacing; y is the top of the capitals."""
    c = img.c; s = s.upper(); c.select_font_face(font, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_NORMAL); c.set_font_size(cap / .727)
    adv = [c.text_extents(ch)[4] for ch in s]; w = sum(adv) + track * (len(s) - 1)
    x0 = x - w / 2 if anchor == 'center' else x - w if anchor == 'right' else x
    def run(stroke):
        px = x0
        for ch, ad in zip(s, adv):
            c.move_to(px, y + cap)
            if stroke: c.text_path(ch)
            else: c.show_text(ch)
            px += ad + track
    if glow:
        c.save(); c.set_operator(cairo.OPERATOR_ADD); run(True); c.set_line_width(1.4); img.src(GLASS_EDGE_RGB, .25); c.stroke(); c.restore()
    img.src(col, a); run(False)
    return w
GLASS_EDGE_RGB = tuple(int(v * 255) for v in GLASS_EDGE)

def label_text(img, x, y, s, col, box=None, font=None, cap=5.0, track=0.0, a=1.0, lower=False):
    """Replacement for the generator's label text: same placement, modern font."""
    target = twidth(s.upper()) if box is None else box
    mtext(img, x + target / 2, y + .4, s, col, cap=min(cap, 4.3), anchor='center', track=.45, a=a)
GH.Cv.text = label_text


# ---------- pieces ----------
def panel(img, x, y, w, h, r=2.0, fill=PANEL, edge=EDGE):
    img.rrect_path(x, y, w, h, r); img.src(fill); img.c.fill()
    img.rrect_path(x + .25, y + .25, w - .5, h - .5, max(.1, r - .25)); img.c.set_line_width(.5); img.src(edge); img.c.stroke()

def glass(img, w, h, pressed=False, on=False, r=None):
    """A see-through glass button: tinted, with a hairline edge and a soft top sheen."""
    c = img.c; r = min(h / 2, 5) if r is None else r
    img.rrect_path(.5, .5, w - 1, h - 1, r); img.src('#000000', .45); c.fill()
    if on or pressed:
        g = cairo.LinearGradient(0, 0, 0, h); a, b = P['btn_on']
        g.add_color_stop_rgba(0, *rgb(b), .75 if on else .35); g.add_color_stop_rgba(1, *rgb(a), .75 if on else .35)
        img.rrect_path(.5, .5, w - 1, h - 1, r); c.set_source(g); c.fill()
    g = cairo.LinearGradient(0, 0, 0, h / 2); g.add_color_stop_rgba(0, 1, 1, 1, .10); g.add_color_stop_rgba(1, 1, 1, 1, 0)
    img.rrect_path(1, 1, w - 2, h / 2, max(.1, r - .5)); c.set_source(g); c.fill()
    if on:
        c.save(); c.set_operator(cairo.OPERATOR_ADD); img.rrect_path(.75, .75, w - 1.5, h - 1.5, r); c.set_line_width(1.6); c.set_source_rgba(*GLASS_EDGE, .35); c.stroke(); c.restore()
    img.rrect_path(.75, .75, w - 1.5, h - 1.5, r); c.set_line_width(.5); c.set_source_rgba(*GLASS_EDGE, .95 if on else .7 if pressed else .5); c.stroke()

def glass_button(P_, w, h, pressed=False, on=False, bg=None, xy=None):
    img = Cv(w, h)
    if bg is not None and xy is not None: img.paste(bg.crop(xy[0], xy[1], xy[0] + w, xy[1] + h), 0, 0)
    else: img.vgrad((0, 0, w - 1, h - 1), '#05080f', '#000000')
    glass(img, w, h, pressed, on)
    return img
GH.button = lambda P_, w, h, pressed=False, on=False: glass_button(P_, w, h, pressed, on)

LED_AT = {('REP', 28): (MAIN_BG, (210, 89)), ('SHUFFLE', 47): (MAIN_BG, (164, 89)), ('EQ', 23): (MAIN_BG, (219, 58)), ('PL', 23): (MAIN_BG, (242, 58)),
          ('ON', 26): (EQ_BG, (14, 18)), ('AUTO', 32): (EQ_BG, (40, 18))}
def led_button(P_, w, h, label, on, pressed):
    bg, xy = LED_AT.get((label, w), (None, None))
    b = glass_button(P_, w, h, pressed, on, bg, xy)
    dot = '#7fe8ff' if on else '#1a3560'
    if on:
        g = cairo.RadialGradient(4.6, h / 2, 0, 4.6, h / 2, 3.2); g.add_color_stop_rgba(0, .5, .9, 1, .6); g.add_color_stop_rgba(1, 0, 0, 0, 0)
        b.c.rectangle(0, 0, 10, h); b.c.set_source(g); b.c.fill()
    b.circle(4.6, h / 2, 1.1, dot)
    mtext(b, 8.2 + (w - 8.2) / 2 - .6, (h - 3.8) / 2, label, '#ffffff' if on else P['btn_fg'], cap=3.8, anchor='center', track=.5)
    return b
GH.led_button = led_button

def icon(img, kind, X, Y, col, s=.82):
    GH.icon.__wrapped__(img, kind, X, Y, col, s) if hasattr(GH.icon, '__wrapped__') else None
_icon = GH.icon
def soft_icon(img, kind, X, Y, col, s=1.0):
    c = img.c; c.save(); c.set_operator(cairo.OPERATOR_ADD)
    g = cairo.RadialGradient(X, Y, 0, X, Y, 7 * s); g.add_color_stop_rgba(0, *GLASS_EDGE, .22); g.add_color_stop_rgba(1, 0, 0, 0, 0)
    c.rectangle(X - 8, Y - 8, 16, 16); c.set_source(g); c.fill(); c.restore()
    _icon(img, kind, X, Y, col, s * .8)
GH.icon = soft_icon


# ---------- sheets ----------
def make_titlebar(P):
    img = Cv(344, 87, (0, 0, 0))
    def bar(sel, label):
        t = Cv(275, 14); t.vgrad((0, 0, 274, 13), '#04070e', '#000000')
        g = cairo.LinearGradient(0, 0, 275, 0)
        for x, a in ((0, 0), (.3, .9 if sel else .35), (.7, .9 if sel else .35), (1, 0)): g.add_color_stop_rgba(x, *GLASS_EDGE, a)
        t.c.rectangle(0, 13.5, 275, .5); t.c.set_source(g); t.c.fill()
        mtext(t, 137.5, 4.6, label, P['title_fg'] if sel else '#4a6a90', cap=4.4, font=TITLE_FONT, track=2.2, anchor='center', glow=sel)
        return t
    lab = 'LMPlayer'
    for y in (0, 29, 57): img.paste(bar(True, lab), 27, y)
    for y in (15, 42, 72): img.paste(bar(False, lab), 27, y)
    def tb(x, y, glyph, pressed):
        b = Cv(9, 9); b.vgrad((0, 0, 8, 8), '#04070e', '#020409')
        if pressed: b.rrect_path(.5, .5, 8, 8, 2); b.src(P['btn_on'][1], .45); b.c.fill()
        col = '#ffffff' if pressed else P['tbtn_fg']
        if glyph == 'x': b.line([(2.8, 2.8), (6.2, 6.2)], col, .6); b.line([(6.2, 2.8), (2.8, 6.2)], col, .6)
        elif glyph == '_': b.line([(2.6, 6.0), (6.4, 6.0)], col, .6)
        elif glyph == 'o': b.c.rectangle(2.8, 2.8, 3.4, 3.4); b.c.set_line_width(.55); b.src(col); b.c.stroke()
        elif glyph == '^': b.line([(2.6, 6.0), (6.4, 6.0)], col, .55); b.line([(2.6, 3.2), (6.4, 3.2)], col, .55)
        img.paste(b, x, y)
    tb(0, 0, 'o', False); tb(0, 9, 'o', True); tb(9, 0, '_', False); tb(9, 9, '_', True)
    tb(18, 0, 'x', False); tb(18, 9, 'x', True); tb(0, 18, '^', False); tb(9, 18, '^', True)
    cl = MAIN_BG.crop(10, 22, 18, 65); panel(cl, 0, 0, 8, 43, 2)
    for i, ch in enumerate('OAIDV'): mtext(cl, 4, 3.4 + i * 8, ch, P['label'], cap=3.6, anchor='center', track=0)
    img.paste(cl, 304, 0); img.paste(cl, 312, 0)
    return img

def make_main(P):
    img = MAIN_BG.crop(0, 0, 275, 116)
    panel(img, 20, 22, 85, 41, 3, '#000000'); panel(img, 108, 23, 159, 14, 2.5, '#000000')
    panel(img, 108, 40, 20, 11, 2, '#000000'); panel(img, 153, 40, 16, 11, 2, '#000000')
    img.circle(73, 31, .8, P['lcd_fg']); img.circle(73, 36, .8, P['lcd_fg'])
    mtext(img, 130.5, 43.2, 'kbps', P['label'], cap=3.8, track=.5); mtext(img, 171.5, 43.2, 'khz', P['label'], cap=3.8, track=.5)
    return img

def make_cbuttons(P):
    img = Cv(136, 36)
    for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next']):
        w = 22 if k == 'next' else 23
        for pr in (0, 1):
            b = glass_button(P, w, 18, pr, False, MAIN_BG, (16 + i * 23, 88)); GH.icon(b, k, w / 2, 9 + pr * .5, P['btn_fg']); img.paste(b, i * 23, pr * 18)
    for pr in (0, 1):
        b = glass_button(P, 22, 16, pr, False, MAIN_BG, (136, 89)); GH.icon(b, 'eject', 11, 8 + pr * .5, P['btn_fg']); img.paste(b, 114, pr * 16)
    return img

def make_monoster(P):
    img = Cv(58, 24)
    for row, lit in ((0, True), (12, False)):
        col = P['acc'][1] if lit else '#2a4a70'
        s = MAIN_BG.crop(239, 41, 268, 53); mtext(s, 14.5, 4.2, 'stereo', col, cap=3.8, anchor='center', track=.5, glow=lit); img.paste(s, 0, row)
        m = MAIN_BG.crop(212, 41, 239, 53); mtext(m, 13.5, 4.2, 'mono', '#2a4a70', cap=3.8, anchor='center', track=.5); img.paste(m, 29, row)
    return img

def knob(t, cx, cy, r, pressed):
    c = t.c; c.save(); c.set_operator(cairo.OPERATOR_ADD)
    g = cairo.RadialGradient(cx, cy, 0, cx, cy, r * 2.2); g.add_color_stop_rgba(0, *GLASS_EDGE, .55 if pressed else .4); g.add_color_stop_rgba(1, 0, 0, 0, 0)
    c.rectangle(0, 0, t.w, t.h); c.set_source(g); c.fill(); c.restore()
    g = cairo.RadialGradient(cx - r * .3, cy - r * .35, 0, cx, cy, r); g.add_color_stop_rgb(0, 1, 1, 1); g.add_color_stop_rgb(1, *rgb('#8fd0ff' if not pressed else '#5fb8ff'))
    c.arc(cx, cy, r, 0, 2 * math.pi); c.set_source(g); c.fill()

def thumb(P_, w, h, pressed=False):  # the knobs on the position, volume, balance and EQ sliders
    t = Cv(w, h, alpha=True)  # see-through around the knob, so no box shows on the slider
    if w > 20: t.rrect_path(3, h / 2 - 1.8, w - 6, 3.6, 1.8); t.src('#9fdcff' if not pressed else '#6fc4ff'); t.c.fill()  # position: a lit pill
    else: knob(t, w / 2, h / 2, min(w, h) / 2 - 1.6, pressed)
    return t
GH.thumb = thumb

def make_posbar(P):
    img = Cv(307, 10, PANEL); bg = MAIN_BG.crop(16, 72, 264, 82); img.paste(bg, 0, 0)
    panel(img, 0, 0, 248, 10, 2.5); img.frect(6, 4.75, 236, .5, '#163a6e')
    img.paste(thumb(P, 29, 10), 248, 0); img.paste(thumb(P, 29, 10, True), 278, 0)
    return img

def make_volume(P, bal=False):
    img = Cv(68, 433, PANEL)
    for i in range(28):
        t = i / 27; f = MAIN_BG.crop(168 if bal else 107, 57, (168 if bal else 107) + 68, 72)
        x0, x1 = (9, 47) if bal else (0, 68); panel(f, x0 + .5, 1, x1 - x0 - 1, 11, 5.5)
        f.rrect_path(x0 + 5, 6, x1 - x0 - 10, 1, .5); f.src('#0c2245'); f.c.fill()
        if bal: a, b = (28 - t * 14, 28 + t * 14)
        else: a, b = (6, 6 + t * 56)
        if b - a > .3:
            g = cairo.LinearGradient(a, 0, b, 0); g.add_color_stop_rgb(0, *rgb(P['acc'][0])); g.add_color_stop_rgb(1, *rgb(P['acc'][1]))
            f.c.save(); f.c.set_operator(cairo.OPERATOR_ADD); f.rrect_path(a, 5, b - a, 3, 1.5); f.c.set_source_rgba(*GLASS_EDGE, .25); f.c.fill(); f.c.restore()
            f.rrect_path(a, 6, b - a, 1, .5); f.c.set_source(g); f.c.fill()
        img.paste(f, 0, i * 15)
    img.paste(thumb(P, 14, 11), 15, 422); img.paste(thumb(P, 14, 11, True), 0, 422)
    return img

def make_shufrep(P):
    img = Cv(92, 85)
    for r, (on, pr) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
        img.paste(led_button(P, 28, 15, 'REP', on, pr), 0, r * 15); img.paste(led_button(P, 47, 15, 'SHUFFLE', on, pr), 28, r * 15)
    for x, lab in ((0, 'EQ'), (23, 'PL')):
        img.paste(led_button(P, 23, 12, lab, 0, 0), x, 61); img.paste(led_button(P, 23, 12, lab, 1, 0), x, 73)
        img.paste(led_button(P, 23, 12, lab, 0, 1), x + 46, 61); img.paste(led_button(P, 23, 12, lab, 1, 1), x + 46, 73)
    return img

def make_eqmain(P, tb):
    _body, _deco = GH.body, GH.deco
    GH.body = lambda P_, w, h, oy=0, total=116: EQ_BG.crop(0, 0, w, h) if (w, h) == (275, 116) else _body(P_, w, h, oy, total)
    GH.deco = lambda img, P_: None
    img = GH.make_eqmain(P, tb)
    GH.body, GH.deco = _body, _deco
    # sliders: dark slots with a thin lit bar
    vc = P['vis']
    for i in range(28):
        f = Cv(14, 63, PANEL); t = i / 27; top = (1 - t) * 56 + 3
        panel(f, .5, .5, 13, 62, 3)
        f.rrect_path(6.5, 4, 1, 55, .5); f.src('#0c2245'); f.c.fill()
        g = cairo.LinearGradient(0, 4, 0, 59)
        for k, col in enumerate(vc): g.add_color_stop_rgb(k / (len(vc) - 1), *rgb(col))
        f.c.save(); f.c.set_operator(cairo.OPERATOR_ADD); f.rrect_path(5.5, top, 3, 59.5 - top, 1.5); f.c.set_source_rgba(*GLASS_EDGE, .22); f.c.fill(); f.c.restore()
        f.rrect_path(6.5, top, 1, 59 - top, .5); f.c.set_source(g); f.c.fill()
        f.frect(4, 31.25, 6, .5, '#2a5590')
        img.paste(f, 13 + (i % 14) * 15, 164 + (i // 14) * 65)
    img.paste(thumb(P, 11, 11), 0, 164); img.paste(thumb(P, 11, 11, True), 0, 176)
    for pr in (0, 1):
        b = glass_button(P, 44, 12, pr, False, EQ_BG, (217, 18)); mtext(b, 22, 4.1, 'presets', P['btn_fg'], cap=3.8, anchor='center', track=.5); img.paste(b, 224, 164 + pr * 12)
    # the title strip: the same bar as the main window, saying EQUALIZER
    t = tb.crop(27, 0, 302, 14); u = tb.crop(27, 15, 302, 29)
    for im, sel in ((t, True), (u, False)):
        im.frect(60, 2, 155, 10, '#020409'); mtext(im, 137.5, 4.6, 'equalizer', P['title_fg'] if sel else '#4a6a90', cap=4.4, font=TITLE_FONT, track=2.2, anchor='center', glow=sel)
    img.paste(t, 0, 134); img.paste(u, 0, 149)
    return img

def make_pledit(P, tb):
    img = Cv(280, 186, (0, 0, 0))
    def top(w, sel, kind):
        t = Cv(w, 20); t.vgrad((0, 0, w - 1, 19), '#04070e', '#000000')
        t.frect(0, 19.5, w, .5, mix(GLASS_EDGE_RGB, '#000000', .1 if sel else .6))
        if kind == 'title':
            mtext(t, w / 2, 7.6, 'playlist', P['title_fg'] if sel else '#4a6a90', cap=4.2, font=TITLE_FONT, track=1.8, anchor='center', glow=sel)
        return t
    for sel, y in ((True, 0), (False, 21)):
        img.paste(top(25, sel, 'l'), 0, y); img.paste(top(100, sel, 'title'), 26, y); img.paste(top(25, sel, 'm'), 127, y); img.paste(top(25, sel, 'r'), 153, y)
    img.paste(tb.crop(18, 0, 27, 9), 153 + 14, 3); img.paste(tb.crop(18, 9, 27, 18), 52, 42)
    l = Cv(12, 29, '#000000'); l.frect(0, 0, .5, 29, EDGE); img.paste(l, 0, 42)
    r = Cv(20, 29, '#000000'); r.frect(19.5, 0, .5, 29, EDGE); r.rrect_path(7, 0, 5, 29, 0); r.src(PANEL); r.c.fill(); r.frect(9.25, 0, .5, 29, '#0c2245'); img.paste(r, 31, 42)
    img.paste(thumb(P, 8, 18), 52, 53); img.paste(thumb(P, 8, 18, True), 61, 53)
    def bottom(w, kind):
        b = Cv(w, 38); b.vgrad((0, 0, w - 1, 37), '#000000', '#04070e'); b.frect(0, 0, w, .5, EDGE)
        if kind == 'l':
            b.frect(0, 0, .5, 38, EDGE)
            for x, lab in ((14, 'add'), (43, 'rem'), (72, 'sel'), (101, 'misc')):
                bt = glass_button(P, 22, 18); mtext(bt, 11, 7, lab, P['btn_fg'], cap=3.8, anchor='center', track=.4); b.paste(bt, x, 8)
        if kind == 'r':
            b.frect(w - .5, 0, .5, 38, EDGE); panel(b, 5, 8, 94, 10, 2, '#000000')
            for i, k in enumerate(['prev', 'play', 'pause', 'stop', 'next', 'eject']):
                x = 2 + [0, 8, 18, 26, 34, 43][i]; b.frect(x, 22, 8, 8, '#000000'); _icon(b, k, x + 4, 26, P['lcd_fg'], .45)
            panel(b, 65, 21, 28, 10, 2, '#000000')
            bt = glass_button(P, 22, 18); mtext(bt, 11, 7, 'list', P['btn_fg'], cap=3.8, anchor='center', track=.4); b.paste(bt, 106, 8)
        return b
    img.paste(bottom(125, 'l'), 0, 72); img.paste(bottom(150, 'r'), 126, 72); img.paste(bottom(25, 'm'), 179, 0)
    return img


def to_pil(cv):
    cv.s.flush()
    if getattr(cv, 'alpha', False): return Image.frombuffer('RGBA', (cv.w * K, cv.h * K), bytes(cv.s.get_data()), 'raw', 'BGRa', cv.s.get_stride(), 1).copy()
    return Image.frombuffer('RGB', (cv.w * K, cv.h * K), bytes(cv.s.get_data()), 'raw', 'BGRX', cv.s.get_stride(), 1).copy()

KNOBS = {'posbar': [(248, 0, 29, 10, False), (278, 0, 29, 10, True)], 'volume': [(15, 422, 14, 11, False), (0, 422, 14, 11, True)],
         'balance': [(15, 422, 14, 11, False), (0, 422, 14, 11, True)], 'eqmain': [(0, 164, 11, 11, False), (0, 176, 11, 11, True)],
         'pledit': [(52, 53, 8, 18, False), (61, 53, 8, 18, True)]}
def cut_knobs(img, knobs):
    """The same sheet, but with the knob cells see-through around the knob."""
    a = Cv(img.w, img.h, alpha=True); a.paste(img, 0, 0)
    for x, y, w, h, pr in knobs: a.put(thumb(P, w, h, pr), x, y)
    return a

def build(out):
    tb = make_titlebar(P)
    hd = {'main': make_main(P), 'titlebar': tb, 'cbuttons': make_cbuttons(P), 'numbers': GH.make_numbers(P), 'text': GH.make_text(P),
          'playpaus': GH.make_playpaus(P), 'monoster': make_monoster(P), 'posbar': make_posbar(P), 'volume': make_volume(P),
          'balance': make_volume(P, True), 'shufrep': make_shufrep(P), 'eqmain': make_eqmain(P, tb), 'pledit': make_pledit(P, tb)}
    for n, knobs in KNOBS.items(): hd[n] = cut_knobs(hd[n], knobs)
    # pixel look: the same art at 1x, except the small displays which keep the crisp pixel font and digits
    px = {n: to_pil(cv).convert('RGBa').reduce(K).convert('RGBA') if cv.alpha else to_pil(cv).reduce(K) for n, cv in hd.items()}
    px['text'] = G1.make_text(P); px['numbers'] = G1.make_numbers(P); px['playpaus'] = G1.make_playpaus(P)
    cols = [P['lcd_bg'], P['lcd_dim']] + P['vis'] + P['osc'] + [P['peak']]
    viscolor = '\r\n'.join('%d,%d,%d, // %d' % (*C(c), i) for i, c in enumerate(cols)) + '\r\n'
    pl = P['pl']; pledit = '[Text]\r\nNormal=%s\r\nCurrent=%s\r\nNormalBG=%s\r\nSelectedBG=%s\r\nFont=Arial\r\n' % (pl['normal'], pl['current'], pl['bg'], pl['sel'])
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, im in px.items():
            if im.mode == 'RGBA':  # see-through knobs: a PNG for LMPlayer, and a flat BMP for other players
                buf = io.BytesIO(); im.save(buf, 'PNG'); z.writestr(n + '.png', buf.getvalue())
                flat = Image.new('RGBA', im.size, (0, 0, 0, 255)); flat.alpha_composite(im); im = flat.convert('RGB')
            z.writestr(n + '.bmp', G1.save_bmp(im))
        z.writestr('viscolor.txt', viscolor); z.writestr('pledit.txt', pledit)
        z.writestr('readme.txt', 'Blue Neon\r\nA built-in skin of LMPlayer.\r\n')
        for n, cv in hd.items(): z.writestr('%s@4x.png' % n, cv.png(), compress_type=zipfile.ZIP_STORED)

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'Blue Neon.wsz'
    build(out); print('%s  %.0f KB' % (out, os.path.getsize(out) / 1024))
