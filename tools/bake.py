"""Generates src/c/shapes.h (digits, sushi and lettering as polygons) and the app icons.

Needs: pip install fonttools brotli shapely pillow
Run:   python3 tools/bake.py path/to/barlow-condensed-latin-800-italic.woff2
"""
import math, os, sys
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import DecomposingRecordingPen
from shapely.geometry import Polygon
from shapely.ops import unary_union
from PIL import Image, ImageDraw
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '')
pts, polys = [], []   # polys: (first point, contours) ; contour ends are marked in the point list

def add(contours):
    first = len(pts); ends = []
    for c in contours:
        c = [(round(x), round(y)) for x, y in c]
        c = [p for i, p in enumerate(c) if p != c[i - 1]]
        if len(c) > 2: ends.append(c)
    for c in ends:
        pts.extend((x, y, 0) for x, y in c[:-1]); pts.append((*c[-1], 1))
    polys.append((first, len(pts) - first)); return len(polys) - 1
def rings(g, tol=0):
    g = g.simplify(tol) if tol else g
    out = []
    for p in (g.geoms if hasattr(g, 'geoms') else [g]):
        out.append(list(p.exterior.coords)[:-1]); out += [list(i.coords)[:-1] for i in p.interiors]
    return out
scale = lambda c, k: [(x * k, y * k) for x, y in c]

# Digits on a 6x10 grid, from the Slashimi watchface. Unit: 1/256 of a cell, centred.
L=[[1,0],[2,0],[2,10],[1,10],[0,9],[0,1]];Rr=[[4,0],[5,0],[6,1],[6,9],[5,10],[4,10]];T=[[1.5,0],[4.5,0],[4.5,2],[1.5,2]];B=[[1.5,8],[4.5,8],[4.5,10],[1.5,10]]
SIX=[[[2.6,0],[5,0],[2,4.6],[2,10],[1,10],[0,9],[0,4.6]],[[1.4,4],[5,4],[6,5],[6,9],[5,10],[1.4,10],[1.4,8],[4,8],[4,6],[1.4,6]]]
D=[[L,Rr,T,B],[[[.9,2],[2.9,0],[4.4,0],[4.4,10],[2.2,10],[2.2,3.1],[.9,4]]],[[[0,3],[0,1],[1,0],[5,0],[6,1],[6,4.4],[2.6,8],[6,8],[6,10],[0,10],[0,7.6],[4,3.6],[4,2],[2,2],[2,3]]],[[[0,0],[6,0],[6,1.8],[4.2,4],[5,4],[6,5],[6,9],[5,10],[0,10],[0,8],[4,8],[4,6],[1.4,6],[1.4,4.4],[3.4,2],[0,2]]],[[[2.6,0],[4.7,0],[2.2,5.6],[6,5.6],[6,7.6],[0,7.6],[0,5.8]],[[3.6,3.6],[5.6,3.6],[5.6,10],[3.6,10]]],[[[0,0],[6,0],[6,2],[2,2],[2,3.8],[5,3.8],[6,4.8],[6,9],[5,10],[0,10],[0,8],[4,8],[4,5.8],[0,5.8]]],SIX,[[[0,0],[6,0],[6,2],[3,10],[.8,10],[3.7,2],[0,2]]],[L,Rr,T,B,[[1.5,4],[4.5,4],[4.5,6],[1.5,6]]],[[[6-x,10-y] for x,y in p] for p in SIX]]
dig, digo = [], []
for d in D:
    g = unary_union([Polygon([(x - 3, y - 5) for x, y in p]).buffer(.001, join_style=2) for p in d])
    dig.append(add([scale(c, 256) for c in rings(g, .01)]))
    digo.append(add([scale(c, 256) for c in rings(g.buffer(.5, join_style=2, mitre_limit=2), .01)]))

# Sushi. Unit: 1/16 of a pixel. Each piece is a list of layers (polygon, colour), the last three being shared.
INK, WH = '#000055', '#FFFFFF'
circ = lambda x, y, r, n=28: [(x + r * math.cos(i * 2 * math.pi / n), y + r * math.sin(i * 2 * math.pi / n)) for i in range(n)]
def shape(p, f): return [(rings(Polygon(p).buffer(4.5, quad_segs=2))[0], INK), (p, f)]
star = [((36 if i % 2 else 55) * math.cos(i * math.pi / 9), (36 if i % 2 else 55) * math.sin(i * math.pi / 9)) for i in range(18)]
P = [
 shape([[-58,16],[-34,-28],[58,-16],[34,28]],'#FF5500')+[([[x-8,20+x*.13],[x+14,-20+x*.13],[x+20,-20+x*.13],[x-2,20+x*.13]],WH) for x in(-30,-6,18)],
 [(circ(0,0,50),INK),(circ(0,0,39),WH),(circ(0,0,20,20),'#FF5500'),([[-4,-19],[19,-4],[12,14],[-2,4]],'#00AA00')],
 shape([[-46,4],[46,4],[52,18],[42,34],[-42,34],[-52,18]],WH)+shape([[-58,6],[-46,-20],[-8,-30],[44,-22],[60,4],[20,-4]],'#FF0000')+[([[-30,-14],[-24,-22],[-6,-8],[-12,-6]],'#FFAAAA'),([[8,-22],[16,-23],[34,-6],[26,-7]],'#FFAAAA')],
 shape([[-48,2],[48,2],[52,30],[-52,30]],WH)+shape([[-54,-26],[54,-26],[56,4],[-56,4]],'#FFFF00')+[([[-54,-8],[55,-8],[55,-3],[-55,-3]],'#FFAA00'),([[-13,-30],[13,-30],[14,34],[-14,34]],INK)],
 shape([[0,-46],[50,36],[-50,36]],WH)+[([[-21,4],[21,4],[21,40],[-21,40]],INK)],
 shape(star,'#55FF00')+[([[-24,-14],[-5,-4],[-22,4]],INK),([[24,-14],[5,-4],[22,4]],INK),([[-16,20],[-8,12],[0,18],[8,12],[16,20],[8,18],[0,24],[-8,18]],INK)],
 shape([[46,0],[84,-36],[76,0],[84,36]],'#0055AA')+shape([[-10,-34],[14,-58],[30,-26]],'#0055AA')+shape([[-84,4],[-50,-30],[0,-40],[56,-4],[56,6],[0,38],[-50,32]],'#0055AA')+[([[-78,8],[52,4],[0,34],[-48,28]],WH),([[-32,-22],[-26,-22],[-18,4],[-26,22],[-32,22],[-26,4]],INK),(circ(-52,-6,9,14),WH),(circ(-53,-6,5,10),INK),([[-4,-2],[24,4],[-4,14]],'#AAAAFF')]]
layers, piece = [], []
def argb(h): return 0xC0 | sum((int(h[i:i+2], 16) // 85) << s for i, s in ((1, 4), (3, 2), (5, 0)))
for p in P:
    piece.append((len(layers), len(p)))
    layers += [(add([scale(q, 16)]), argb(f)) for q, f in p]

# Barlow Condensed ExtraBold Italic. Unit: 1/1024 em, y = 0 at the middle of the capitals.
f = TTFont(sys.argv[1]); gs = f.getGlyphSet(); cmap = f.getBestCmap(); k = 1024 / f['head'].unitsPerEm; mid = f['OS/2'].sCapHeight / 2
CH = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!?-+.'"
glyph = []
for ch in CH:
    pen = DecomposingRecordingPen(gs); gs[cmap[ord(ch)]].draw(pen); cs, cur = [], None
    for op, a in pen.value:
        if op == 'moveTo': cur = [a[0]]
        elif op == 'lineTo': cur.append(a[0])
        elif op == 'curveTo':
            p0 = cur[-1]
            for i in range(1, 6): t = i / 5; cur.append(tuple((1-t)**3*p0[j]+3*(1-t)**2*t*a[0][j]+3*(1-t)*t*t*a[1][j]+t**3*a[2][j] for j in (0, 1)))
        elif op == 'qCurveTo':
            off = list(a)
            while len(off) > 1:
                c0 = off.pop(0); e = off[0] if len(off) == 1 else tuple((c0[j] + off[0][j]) / 2 for j in (0, 1)); p0 = cur[-1]
                for i in range(1, 4): t = i / 3; cur.append(tuple((1-t)**2*p0[j]+2*(1-t)*t*c0[j]+t*t*e[j] for j in (0, 1)))
        elif op in ('closePath', 'endPath'): cs.append(cur)
    g = Polygon()
    for c in cs: g = g.symmetric_difference(Polygon([(x * k, -(y - mid) * k) for x, y in c]).buffer(0))
    a = add(rings(g, 5)); o = 0
    if ch in 'SLAHIMRU': o = add([rings(g.buffer(66, quad_segs=1), 6)[0]])
    glyph.append((a, o, round(gs[cmap[ord(ch)]].width * k)))
m = max(n for _, n in polys)
with open(R + 'src/c/shapes.h', 'w') as h:
    w = lambda n, t, a: h.write(f'static const {t} {n}[] = {{{",".join(a)}}};\n')
    h.write('// Generated by tools/bake.py\n#pragma once\n#include <pebble.h>\n#define MAX_PTS %d\ntypedef struct { int16_t x, y; } Pt; // bit 0 of x marks the end of a contour\n' % m)
    w('PTS', 'Pt', ('{%d,%d}' % (x * 2 + e, y) for x, y, e in pts))
    w('POLY', 'uint16_t', (str(a) for a, _ in polys + [(len(pts), 0)]))
    w('DIG', 'uint8_t', map(str, dig)); w('DIG_LINE', 'uint8_t', map(str, digo))
    h.write('typedef struct { uint8_t poly, col; } Part;\n'); w('PARTS', 'Part', ('{%d,%d}' % l for l in layers))
    h.write('typedef struct { uint8_t first, count; } Piece;\n'); w('PIECES', 'Piece', ('{%d,%d}' % p for p in piece))
    h.write('typedef struct { uint8_t poly, line; uint16_t adv; } Glyph;\n#define CHARS "%s"\n' % CH); w('GLYPHS', 'Glyph', ('{%d,%d,%d}' % g for g in glyph))
print(len(polys), 'polygons', len(pts), 'points, longest', m)

# Icons: an onigiri cut in two
def icon(n, sq):
    s = 8; im = Image.new('RGBA', (n * s, n * s), (0, 0, 0, 0)); u = n * s / 100
    base = Image.new('RGBA', im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(base); q = lambda p: [(u * (50 + x * .78), u * (54 + y * .78)) for x, y in p]
    for p, c in P[4]: d.polygon(q(p), fill=c)
    if sq:
        b = ImageDraw.Draw(im); b.rectangle([0, 0, n * s, n * s], fill='#FFAAAA')
        for a, z, c in ((20, 34, WH), (34, 78, '#FFFFAA'), (78, 96, '#AAFFFF'), (96, 150, '#AAAAFF')): b.polygon([(0, (a + 20) * u), (100 * u, (a - 24) * u), (100 * u, (z - 24) * u), (0, (z + 20) * u)], fill=c)
    ang = math.radians(-38); nx, ny = -math.sin(ang), math.cos(ang)
    for side in (-1, 1):
        m = Image.new('L', im.size, 0); e = lambda t, o: (u * (50 + math.cos(ang) * t + nx * o), u * (52 + math.sin(ang) * t + ny * o))
        ImageDraw.Draw(m).polygon([e(-200, 0), e(200, 0), e(200, 200 * side), e(-200, 200 * side)], fill=255)
        half = Image.new('RGBA', im.size, (0, 0, 0, 0)); half.paste(base, (0, 0), m); o = Image.new('RGBA', im.size, (0, 0, 0, 0))
        o.paste(half, (round(nx * side * 5 * u), round(ny * side * 5 * u))); im.alpha_composite(o)
    return im.resize((n, n), Image.LANCZOS)
icon(25, False).save(R + 'resources/icon.png'); icon(144, True).save(R + 'store/icon_large_144.png'); icon(48, True).save(R + 'store/icon_small_48.png')
