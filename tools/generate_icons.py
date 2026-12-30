"""Generate original 128px, 8-bit indexed Vita LiveArea icons (requires Pillow)."""
from pathlib import Path
from PIL import Image, ImageDraw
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
    def poly(points, fill):
        d.polygon([box(p) for p in points], fill=fill)
    # Ring remains visible when the system crops the bubble to a circle.
    oval((5,5,123,123),None,tuple(int(v*.45) for v in accent),2)
    oval((9,9,119,119),None,(64,83,101),1)
    # Original gamepad silhouette with soft two-tone layers and asymmetric accents.
    dark=(12,24,40); pale=(235,246,255); mid=(187,207,225)
    # Silhouette: rounded base with curved left and right hand grips.
    rect((27,34,101,76),19,dark)
    oval((17,48,51,88),dark); oval((77,48,111,88),dark)
    rect((28,37,100,73),17,pale)
    oval((20,49,50,84),pale); oval((78,49,108,84),pale)
    rect((40,34,58,41),3,mid); rect((70,34,88,41),3,mid)
    rect((33,47,39,66),2,dark); rect((26,54,46,60),2,dark)
    oval((81,45,88,52),accent); oval((90,54,97,61),dark)
    oval((81,63,88,70),dark); oval((72,54,79,61),dark)
    oval((47,60,61,74),dark); oval((63,60,77,74),dark)
    oval((50,63,58,71),mid); oval((66,63,74,71),mid)
    rect((57,47,71,50),1.3,dark)
    # Circular lower-right action badge, sized to remain legible at 64px.
    oval((70,71,115,116), (9,19,30), dark, 2)
    oval((74,75,111,112), accent)
    if kind == "install":
        line([(92.5,82),(92.5,99)],dark,4)
        poly([(84,93),(101,93),(92.5,103)],dark)
        line([(82,105),(103,105)],dark,3)
    else:
        line([(79,95),(85,95),(89,86),(94,102),(99,92),(106,92)],dark,3.8)
    small=img.resize((128,128),Image.Resampling.LANCZOS)
    dest.parent.mkdir(parents=True, exist_ok=True)
    small.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(dest, format="PNG", bits=8, optimize=True)

make_icon(ROOT/"installer/sce_sys/icon0.png", (65,221,160), "install")
make_icon(ROOT/"controller-test/sce_sys/icon0.png", (67,166,255), "test")
