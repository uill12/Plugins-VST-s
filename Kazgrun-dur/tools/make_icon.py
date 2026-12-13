"""Draws the Kazgrun-dur app icon (merged-core sigil on a bronze plate).
Writes plugin/icon/icon.png (1024) and installer/kazgrun-dur.ico."""
import sys
from PIL import Image, ImageDraw, ImageFilter

root = sys.argv[1] if len(sys.argv) > 1 else "."
S = 2048                       # supersampled, scaled to 1024
img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
m = S * 0.04
d.rounded_rectangle([m, m, S - m, S - m], radius=S * 0.2, fill=(21, 17, 11, 255), outline=(138, 106, 62, 255), width=int(S * 0.018))
# warm glow behind the sigil
glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(glow).ellipse([S * 0.22, S * 0.2, S * 0.78, S * 0.76], fill=(232, 190, 94, 70))
img = Image.alpha_composite(img, glow.filter(ImageFilter.GaussianBlur(S * 0.08)))
d = ImageDraw.Draw(img)
k = S * 0.70 / 24; ox = S * 0.15; oy = S * 0.14
P = lambda x, y: (ox + x * k, oy + y * k)
gold = (232, 190, 94, 255)
d.line([P(12, 3.5), P(4.6, 16.3), P(19.4, 16.3), P(12, 3.5)], fill=(232, 190, 94, 150), width=int(0.8 * k), joint="curve")
cx, cy = P(12, 12.5); r = 5.5 * k
d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=gold, width=int(1.5 * k))
for (x, y), c in (((12, 3.5), (224, 179, 84, 255)), ((4.6, 16.3), (111, 155, 255, 255)), ((19.4, 16.3), (224, 105, 74, 255))):
    px, py = P(x, y); rr = 2.4 * k
    d.ellipse([px - rr, py - rr, px + rr, py + rr], fill=c)
out = img.resize((1024, 1024), Image.LANCZOS)
out.save(f"{root}/plugin/icon/icon.png")
out.save(f"{root}/installer/kazgrun-dur.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
