"""Generate original 128px, 8-bit indexed Vita LiveArea icons.
Requires Pillow and the DejaVu Sans Bold font (standard Linux font package).
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math

ROOT = Path(__file__).resolve().parents[1]
S = 4
N = 128 * S

def make_icon(dest, accent, kind):
    img = Image.new("RGB", (N, N))
    pix = img.load()
    for y in range(N):
        for x in range(N):
            u, v = x / S, y / S
            light = max(0, 1 - math.hypot(u-43, v-33)/104)
            pix[x, y] = tuple(round(a + (b-a)*light) for a,b in zip((8,15,29),(26,46,66)))
    d = ImageDraw.Draw(img)
    def box(coords): return tuple(round(c*S) for c in coords)
    def oval(coords, fill, outline=None, width=1):
        d.ellipse(box(coords), fill=fill, outline=outline, width=round(width*S))
    def rect(coords, radius, fill, outline=None, width=1):
        d.rounded_rectangle(box(coords), radius=round(radius*S), fill=fill, outline=outline, width=round(width*S))
    def line(points, fill, width=1):
        d.line([box(p) for p in points], fill=fill, width=round(width*S), joint="curve")
    def arc_points(x,y,rx,ry,a,b):
        return [(x+rx*math.cos(math.radians(a+(b-a)*i/24)),
                 y+ry*math.sin(math.radians(a+(b-a)*i/24))) for i in range(25)]
    def bezier(p0,p1,p2,p3):
        return [((1-t)**3*p0[0]+3*(1-t)**2*t*p1[0]+3*(1-t)*t*t*p2[0]+t**3*p3[0],
                 (1-t)**3*p0[1]+3*(1-t)**2*t*p1[1]+3*(1-t)*t*t*p2[1]+t**3*p3[1])
                for t in (i/20 for i in range(21))]
    # Ring is inset so it survives LiveArea's circular mask.
    oval((5,5,123,123),None,tuple(int(v*.55) for v in accent),2)
    oval((9,9,119,119),None,(64,83,101),1)
    dark=(12,24,40); pale=(235,246,255)
    if kind=="install":
        # Bold P3 lettering, centered; no Sony logos or game assets.
        font=ImageFont.truetype("DejaVuSans-Bold.ttf", 53*S)
        b=d.textbbox((0,0),"P3",font=font)
        d.text((64*S-(b[2]-b[0])/2-b[0],43*S-(b[3]-b[1])/2-b[1]),"P3",font=font,fill=pale)
        # Custom chain-link connection symbol, tilted 45 degrees. Two open
        # rounded link shapes joined by a central stroke, readable at 64px.
        def rot(p):
            x,y=p; c=math.sqrt(.5)
            return (64+c*(x+y),87+c*(-x+y))
        a=[(-3,-8),(-14,-8)]+arc_points(-14,0,8,8,-90,-270)+[(-3,8)]
        b=[(3,8),(14,8)]+arc_points(14,0,8,8,90,-90)+[(3,-8)]
        for path in (a,b):
            pts=[rot(p) for p in path]; line(pts,accent,5)
            for x,y in (pts[0],pts[-1]):oval((x-2.5,y-2.5,x+2.5,y+2.5),accent)
        ends=[rot((-8,0)),rot((8,0))]
        line(ends,accent,5)
        for x,y in ends:oval((x-2.5,y-2.5,x+2.5,y+2.5),accent)
    else:
        # Original, unfilled gamepad outline. Curved grips and thumb controls
        # make it identifiable even at small bubble sizes.
        points=[(38,33),(90,33)]
        points+=bezier((90,33),(104,33),(108,53),(112,72))[1:]
        points+=bezier((112,72),(116,91),(102,99),(91,86))[1:]
        points+=bezier((91,86),(83,77),(80,75),(76,75))[1:]
        points.append((52,75))
        points+=bezier((52,75),(48,75),(45,77),(37,86))[1:]
        points+=bezier((37,86),(26,99),(12,91),(16,72))[1:]
        points+=bezier((16,72),(20,53),(24,33),(38,33))[1:]
        line(points,pale,4)
        line([(36,45),(36,63)],pale,3.5)
        line([(27,54),(45,54)],pale,3.5)
        for x,y in ((88,46),(96,54),(88,62),(80,54)):
            oval((x-2.5,y-2.5,x+2.5,y+2.5),accent)
        oval((47,59,59,71),None,pale,2.5); oval((65,59,77,71),None,pale,2.5)
        rect((57,43,71,46),1.5,pale)
        # Tester action badge. Circle protects the waveform from the outline.
        oval((72,73,115,116),(9,19,30),dark,1.5)
        oval((76,77,111,112),accent)
        line([(80,95),(86,95),(89,86),(94,102),(99,92),(106,92)],dark,3)
    small=img.resize((128,128),Image.Resampling.LANCZOS)
    dest.parent.mkdir(parents=True, exist_ok=True)
    small.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(dest, format="PNG", bits=8, optimize=True)

make_icon(ROOT/"installer/sce_sys/icon0.png", (65,221,160), "install")
make_icon(ROOT/"controller-test/sce_sys/icon0.png", (67,166,255), "test")
