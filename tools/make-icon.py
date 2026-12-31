#!/usr/bin/env python3
"""Generates the Lemmings PS5 launcher icon (512x512, supersampled from 1024)."""
from pathlib import Path
import math
import random
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
S = 1024
OUT = ROOT / "sce_sys" / "icon0.png"
rng = random.Random(1991)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def vgrad(size, stops):
    w, h = size
    img = Image.new("RGB", (1, h))
    px = img.load()
    for y in range(h):
        t = y / max(1, h - 1)
        for i in range(len(stops) - 1):
            y0, c0 = stops[i]
            y1, c1 = stops[i + 1]
            if y0 <= y <= y1:
                px[0, y] = lerp(c0, c1, (y - y0) / max(1, y1 - y0))
                break
    return img.resize((w, h))


def leaf(draw, cx, cy, length, width, angle, fill, outline=None, ow=0):
    pts = []
    for k in range(28):
        t = 2 * math.pi * k / 28
        u = math.cos(t) * length / 2
        v = math.sin(t) * width / 2 * (0.75 + 0.25 * abs(math.cos(t)))
        x = cx + u * math.cos(angle) - v * math.sin(angle)
        y = cy + u * math.sin(angle) + v * math.cos(angle)
        pts.append((x, y))
    if outline and ow:
        big = []
        for k in range(28):
            t = 2 * math.pi * k / 28
            u = math.cos(t) * (length / 2 + ow)
            v = math.sin(t) * (width / 2 + ow)
            x = cx + u * math.cos(angle) - v * math.sin(angle)
            y = cy + u * math.sin(angle) + v * math.cos(angle)
            big.append((x, y))
        draw.polygon(big, fill=outline)
    draw.polygon(pts, fill=fill)
    # light vein
    vein = []
    for k in range(9):
        u = -length * 0.32 + length * 0.64 * k / 8
        x = cx + u * math.cos(angle)
        y = cy + u * math.sin(angle)
        vein.append((x, y))
    draw.line(vein, fill=(255, 255, 255, 70), width=max(2, int(width * 0.10)))


def text_with_outline(img, xy, text, font, fill, stroke_fill, stroke_width, anchor="mm", gradient=None):
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.text(xy, text, font=font, fill=fill, anchor=anchor, stroke_width=stroke_width, stroke_fill=stroke_fill)
    img.alpha_composite(layer)
    if gradient:
        mask = Image.new("L", img.size, 0)
        md = ImageDraw.Draw(mask)
        md.text(xy, text, font=font, fill=255, anchor=anchor)
        grad = Image.new("RGBA", img.size)
        gp = grad.load()
        top, bottom = gradient[0], gradient[1]
        y0 = xy[1] - 90
        y1 = xy[1] + 90
        for y in range(img.size[1]):
            t = min(1.0, max(0.0, (y - y0) / max(1, y1 - y0)))
            c = lerp(top, bottom, t)
            for x in range(0, img.size[0], 1):
                gp[x, y] = (c[0], c[1], c[2], 255)
        img.paste(grad, (0, 0), mask)


img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

# --- background sky / sunset valley ---
sky = vgrad((S, S), [
    (0, (8, 14, 46)), (170, (28, 38, 108)), (330, (92, 66, 150)),
    (470, (224, 104, 112)), (560, (255, 168, 106)), (620, (255, 210, 138)),
    (700, (146, 86, 66)), (1024, (70, 38, 28)),
]).convert("RGBA")
img.alpha_composite(sky)
d = ImageDraw.Draw(img)
# stars
for i in range(85):
    x = rng.randint(40, S - 40)
    y = rng.randint(30, 420)
    r = rng.choice([2, 2, 3, 3, 4, 5])
    a = rng.randint(110, 235)
    d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 248, 225, a))
# sun glow + disc
glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
gd = ImageDraw.Draw(glow)
gd.ellipse([672, 218, 900, 446], fill=(255, 190, 120, 170))
glow = glow.filter(ImageFilter.GaussianBlur(46))
img.alpha_composite(glow)
d = ImageDraw.Draw(img)
d.ellipse([716, 250, 868, 402], fill=(255, 236, 178, 255))
d.ellipse([742, 272, 842, 372], fill=(255, 250, 224, 255))
# clouds
for cx, cy, cw, ch, a in [(210, 245, 170, 38, 95), (560, 195, 130, 30, 80), (790, 470, 210, 34, 110), (310, 470, 160, 28, 75)]:
    cl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cd = ImageDraw.Draw(cl)
    cd.rounded_rectangle([cx - cw // 2, cy - ch // 2, cx + cw // 2, cy + ch // 2], radius=ch // 2, fill=(255, 214, 214, a))
    cd.ellipse([cx - cw * 0.3, cy - ch * 0.95, cx + cw * 0.05, cy + ch * 0.4], fill=(255, 224, 228, a))
    cl = cl.filter(ImageFilter.GaussianBlur(7))
    img.alpha_composite(cl)
d = ImageDraw.Draw(img)
# mountains
far = [(0, 610)]
for x in range(0, S + 1, 32):
    y = 590 + 42 * math.sin(x * 0.006 + 1.0) + 22 * math.sin(x * 0.017 + 2.2) + 8 * math.sin(x * 0.05)
    far.append((x, int(y)))
far += [(S, S), (0, S)]
d.polygon(far, fill=(86, 78, 150, 235))
mid = [(0, 660)]
for x in range(0, S + 1, 32):
    y = 665 + 30 * math.sin(x * 0.009 + 4.0) + 16 * math.sin(x * 0.026 + 1.2)
    mid.append((x, int(y)))
mid += [(S, S), (0, S)]
d.polygon(mid, fill=(48, 42, 104, 245))
# back pines
for i in range(9):
    px = 60 + i * 118 + rng.randint(-22, 22)
    ph = rng.randint(70, 130)
    base = 720
    for k in range(3):
        half = 20 + k * 14
        top = base - ph + k * ph * 0.24
        d.polygon([(px - half, top + ph * 0.42), (px + half, top + ph * 0.42), (px, top)], fill=(24, 32, 62, 255))

# --- foreground grassy cliff ---
dirt_top = []
for x in range(0, S + 1, 16):
    y = 792 + 14 * math.sin(x * 0.012 + 0.8) + 6 * math.sin(x * 0.04)
    dirt_top.append((x, int(y)))
d.polygon(dirt_top + [(S, S), (0, S)], fill=(120, 70, 44, 255))
# dirt strata
for k in range(6):
    y = 850 + k * 30
    d.line([(30, y + 8 * math.sin(k)), (S - 30, y - 6 * math.cos(k * 1.7))], fill=(96, 54, 34, 90), width=6)
# grass strip
grass = [(x, y) for x, y in dirt_top]
poly = []
for x, y in dirt_top:
    poly.append((x, y - 22))
for x, y in reversed(dirt_top):
    poly.append((x, y + 8))
d.polygon(poly, fill=(64, 172, 76, 255))
for x, y in dirt_top:
    d.ellipse([x - 18, y - 26, x + 18, y + 2], fill=(100, 214, 88, 255))
    d.ellipse([x - 12, y - 30, x + 10, y - 8], fill=(170, 238, 98, 255))
# small flowers
for fx, col in [(95, (255, 143, 171)), (905, (255, 243, 196)), (855, (126, 232, 255)), (140, (255, 200, 87))]:
    fy = 782
    d.line([(fx, fy + 18), (fx, fy - 10)], fill=(47, 125, 71, 255), width=6)
    for k in range(5):
        a = k * 2 * math.pi / 5
        px = fx + 12 * math.cos(a)
        py = fy - 14 + 12 * math.sin(a)
        d.ellipse([px - 9, py - 9, px + 9, py + 9], fill=col + (255,))
    d.ellipse([fx - 7, fy - 21, fx + 7, fy - 7], fill=(255, 216, 94, 255))

# --- lemming hero (large, side view facing right) ---
ink = (24, 18, 38, 255)
skin = (255, 220, 190, 255)
skin_light = (255, 235, 214, 255)
skin_shade = (238, 166, 134, 255)
nose_c = (255, 172, 150, 255)
tunic_a = (92, 138, 255, 255)
tunic_b = (42, 72, 196, 255)
tunic_dark = (28, 48, 142, 255)
boot = (246, 232, 208, 255)
hair_ink = (18, 66, 44, 255)
leaf_dark = (34, 116, 56, 255)
leaf_mid = (60, 166, 62, 255)
leaf_light = (106, 214, 74, 255)
leaf_hi = (172, 244, 94, 255)


def P(x, y):
    return (x, y)


# shadow under hero
sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(sh).ellipse([205, 745, 640, 820], fill=(10, 8, 24, 150))
img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(10)))
d = ImageDraw.Draw(img)

# legs / boots (two short legs, walking stance)
def leg(hip, foot, fill, back=False):
    d.line([hip, foot], fill=ink, width=70)
    d.line([hip, foot], fill=(40, 58, 150, 255) if back else (50, 82, 198, 255), width=44)
    fx, fy = foot
    d.rounded_rectangle([fx - 66, fy - 32, fx + 74, fy + 26], radius=30, fill=ink)
    d.rounded_rectangle([fx - 56, fy - 22, fx + 64, fy + 16], radius=24, fill=boot if not back else (228, 212, 186, 255))
    d.rounded_rectangle([fx - 34, fy + 2, fx + 56, fy + 12], radius=6, fill=(206, 186, 158, 255))


leg((430, 610), (355, 742), tunic_dark, back=True)
leg((485, 610), (540, 738), tunic_b, back=False)

# back arm (behind torso)
d.line([(470, 502), (585, 492)], fill=ink, width=72)
d.line([(470, 502), (585, 492)], fill=(44, 78, 208, 255), width=46)
d.line([(585, 492), (624, 488)], fill=ink, width=56)
d.line([(585, 492), (624, 488)], fill=skin, width=32)
d.ellipse([598, 458, 654, 514], fill=ink)
d.ellipse([608, 468, 644, 504], fill=skin)

# mallet held up to the right, clear of the face
handle_start = (664, 526)
handle_end = (802, 292)
d.line([handle_start, handle_end], fill=ink, width=48)
d.line([handle_start, handle_end], fill=(201, 141, 82, 255), width=30)
d.line([handle_start, handle_end], fill=(233, 184, 119, 190), width=9)
hx, hy = 804, 228
d.rounded_rectangle([hx - 108, hy - 74, hx + 108, hy + 74], radius=36, fill=ink)
d.rounded_rectangle([hx - 94, hy - 60, hx + 94, hy + 60], radius=28, fill=(190, 126, 72, 255))
d.rounded_rectangle([hx - 78, hy - 46, hx + 54, hy + 10], radius=18, fill=(233, 184, 119, 255))
d.rounded_rectangle([hx - 40, hy + 4, hx + 40, hy + 34], radius=12, fill=(158, 100, 54, 255))

# torso tunic
d.rounded_rectangle([345, 470, 585, 690], radius=78, fill=ink)
d.rounded_rectangle([362, 486, 568, 682], radius=64, fill=tunic_a)
# lower tunic shade
shade_layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(shade_layer).rounded_rectangle([362, 580, 568, 690], radius=58, fill=(28, 48, 142, 180))
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle([362, 486, 568, 682], radius=64, fill=255)
img.paste(tunic_b, (0, 0), Image.composite(shade_layer.split()[3], Image.new("L", (S, S), 0), mask))
d = ImageDraw.Draw(img)
d.rounded_rectangle([382, 512, 430, 580], radius=24, fill=(255, 255, 255, 34))
# collar
d.rounded_rectangle([470, 462, 556, 524], radius=26, fill=ink)
d.rounded_rectangle([484, 474, 542, 512], radius=18, fill=(246, 237, 220, 255))

# hair behind / crown: big leafy mane
hair_center = (398, 345)
clumps = [(-122, -30, 82), (-100, -108, 86), (-30, -150, 90), (58, -136, 86),
          (122, -78, 82), (-150, 36, 70), (28, -180, 74), (-60, 40, 66)]
for cx, cy, r in clumps:
    x0, y0 = hair_center[0] + cx, hair_center[1] + cy
    d.ellipse([x0 - r - 18, y0 - r - 18, x0 + r + 18, y0 + r + 18], fill=hair_ink)
for cx, cy, r in clumps:
    x0, y0 = hair_center[0] + cx, hair_center[1] + cy
    d.ellipse([x0 - r, y0 - r, x0 + r, y0 + r], fill=leaf_dark)
fronds = [
    (-154, -18, 145, 62, 1.10, leaf_mid), (-132, -92, 165, 64, 0.80, leaf_light),
    (-76, -154, 170, 64, 0.48, leaf_hi), (-6, -182, 160, 62, 0.16, leaf_light),
    (64, -150, 155, 60, -0.22, leaf_mid), (120, -92, 150, 58, -0.62, leaf_mid),
    (142, -21, 132, 56, -0.98, leaf_dark), (-158, 54, 120, 52, 1.38, leaf_dark),
    (-70, -76, 140, 56, 0.66, leaf_light), (20, -96, 138, 54, 0.26, leaf_hi),
]
for ox, oy, ln, wd, ang, col in fronds:
    leaf(d, hair_center[0] + ox, hair_center[1] + oy, ln, wd, ang, col)
# back soft tufts
leaf(d, hair_center[0] - 146, hair_center[1] + 22, 108, 46, 1.58, leaf_mid)

# face: profile oval with protruding nose
face_c = (498, 372)
d.rounded_rectangle([face_c[0] - 142, face_c[1] - 140, face_c[0] + 132, face_c[1] + 146], radius=128, fill=ink)
d.rounded_rectangle([face_c[0] - 124, face_c[1] - 122, face_c[0] + 114, face_c[1] + 128], radius=114, fill=skin)
# forehead highlight / jaw shade
d.ellipse([face_c[0] - 70, face_c[1] - 112, face_c[0] + 50, face_c[1] - 30], fill=(skin_light[0], skin_light[1], skin_light[2], 120))
d.ellipse([face_c[0] - 90, face_c[1] + 42, face_c[0] - 10, face_c[1] + 116], fill=(skin_shade[0], skin_shade[1], skin_shade[2], 110))
# nose / muzzle
nose_cx, nose_cy = face_c[0] + 138, face_c[1] + 26
d.ellipse([nose_cx - 98, nose_cy - 94, nose_cx + 98, nose_cy + 94], fill=ink)
d.ellipse([nose_cx - 80, nose_cy - 76, nose_cx + 80, nose_cy + 76], fill=skin_light)
d.ellipse([nose_cx - 26, nose_cy - 44, nose_cx + 56, nose_cy + 34], fill=nose_c)
d.ellipse([nose_cx + 8, nose_cy - 46, nose_cx + 44, nose_cy - 10], fill=(255, 255, 255, 150))
d.ellipse([nose_cx - 54, nose_cy + 20, nose_cx - 10, nose_cy + 52], fill=(skin_shade[0], skin_shade[1], skin_shade[2], 130))

# eye: big oval white, iris blue-violet, highlights
ecx, ecy = face_c[0] + 8, face_c[1] - 28
d.rounded_rectangle([ecx - 66, ecy - 88, ecx + 66, ecy + 88], radius=58, fill=ink)
d.rounded_rectangle([ecx - 48, ecy - 70, ecx + 48, ecy + 70], radius=46, fill=(255, 255, 255, 255))
icx, icy = ecx + 14, ecy + 8
d.ellipse([icx - 34, icy - 38, icx + 34, icy + 38], fill=(92, 98, 221, 255))
d.ellipse([icx - 24, icy - 4, icx + 24, icy + 42], fill=(57, 60, 168, 255))
d.ellipse([icx - 16, icy - 18, icx + 16, icy + 14], fill=(28, 23, 55, 255))
d.ellipse([icx - 20, icy - 32, icx - 4, icy - 16], fill=(255, 255, 255, 255))
d.ellipse([icx + 14, icy + 18, icx + 24, icy + 28], fill=(255, 255, 255, 180))
# cheek
d.ellipse([face_c[0] - 58, face_c[1] + 34, face_c[0] - 14, face_c[1] + 68], fill=(255, 150, 132, 100))
# smile
d.arc([face_c[0] + 18, face_c[1] + 48, face_c[0] + 112, face_c[1] + 118], 20, 140, fill=ink, width=10)

# front fringe over forehead
fringe = [
    (face_c[0] - 68, face_c[1] - 138, 78, 38, 0.55, leaf_mid),
    (face_c[0] + 2, face_c[1] - 152, 88, 40, 0.25, leaf_hi),
    (face_c[0] + 66, face_c[1] - 132, 76, 36, 0.05, leaf_light),
    (face_c[0] + 112, face_c[1] - 86, 67, 34, -0.35, leaf_mid),
    (face_c[0] - 112, face_c[1] - 88, 72, 34, 0.90, leaf_light),
]
for fx, fy, ln, wd, ang, col in fringe:
    leaf(d, fx, fy, ln, wd, ang, col, outline=hair_ink)
# top highlight fronds
leaf(d, hair_center[0] - 92, hair_center[1] - 122, 92, 34, 0.55, leaf_hi, outline=None)
leaf(d, hair_center[0] + 24, hair_center[1] - 152, 86, 32, 0.12, leaf_hi, outline=None)

# front arm in front of tunic reaching hand toward the handle
d.line([(525, 556), (648, 536)], fill=ink, width=74)
d.line([(525, 556), (648, 536)], fill=(52, 88, 218, 255), width=48)
d.line([(648, 536), (674, 532)], fill=ink, width=58)
d.line([(648, 536), (674, 532)], fill=skin, width=34)
d.ellipse([646, 502, 706, 562], fill=ink)
d.ellipse([656, 512, 696, 552], fill=skin)
# cuff
d.ellipse([620, 512, 664, 556], fill=ink)
d.ellipse([628, 520, 656, 548], fill=(246, 237, 220, 255))

# --- title plate ---
# subtitle pill
font_sub = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 34)
sub = "30 NIVEAUX  +  EDITEUR"
sw = d.textlength(sub, font=font_sub)
pill_w = int(sw + 96)
d.rounded_rectangle([S // 2 - pill_w // 2, 902, S // 2 + pill_w // 2, 968], radius=33, fill=(14, 22, 44, 225))
d.rounded_rectangle([S // 2 - pill_w // 2, 902, S // 2 + pill_w // 2, 968], radius=33, outline=(255, 200, 90, 220), width=4)
d.text((S // 2, 935), sub, font=font_sub, fill=(255, 226, 150, 255), anchor="mm")

font_title = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 150)
title = "LEMMINGS"
# shadow
d.text((S // 2 + 8, 824 + 12), title, font=font_title, fill=(6, 8, 24, 170), anchor="mm")
d.text((S // 2, 824), title, font=font_title, fill=(255, 255, 255, 255), anchor="mm",
       stroke_width=20, stroke_fill=(16, 14, 38, 255))
text_with_outline(img, (S // 2, 824), title, font_title, (255, 216, 120, 255), (16, 14, 38, 255), 0,
                  gradient=((255, 248, 210), (255, 150, 56)))

# --- rounded square mask + bevel border ---
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle([18, 18, S - 18, S - 18], radius=170, fill=255)
final = Image.new("RGBA", (S, S), (0, 0, 0, 0))
final.paste(img, (0, 0), mask)
fd = ImageDraw.Draw(final)
fd.rounded_rectangle([18, 18, S - 18, S - 18], radius=170, outline=(255, 216, 130, 235), width=10)
fd.rounded_rectangle([30, 30, S - 30, S - 30], radius=158, outline=(255, 255, 255, 45), width=4)

final = final.resize((512, 512), Image.LANCZOS)
OUT.parent.mkdir(parents=True, exist_ok=True)
final.save(OUT)
print("wrote", OUT)
