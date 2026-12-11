"""Recreate the ThemeFlip app icon. Requires Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import math

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'assets'
ASSETS.mkdir(exist_ok=True)
S = 1024
canvas = Image.new('RGBA', (S, S), (0, 0, 0, 0))

# Rounded-edge indigo/violet gradient on an alpha background.
gradient = Image.new('RGB', (S, S))
p = gradient.load()
for y in range(S):
    for x in range(S):
        t = (0.55*x + 0.45*y) / (S - 1)
        t = max(0.0, min(1.0, t))
        p[x, y] = (int(23 + 38*t), int(29 + 20*t), int(56 + 105*t))
mask = Image.new('L', (S, S), 0)
d = ImageDraw.Draw(mask)
d.rounded_rectangle((42,42,982,982), radius=228, fill=255)
canvas.paste(gradient, (0,0), mask)

# A soft pool of light behind the dual light/dark symbol.
glow = Image.new('RGBA', (S, S), (0,0,0,0))
g = ImageDraw.Draw(glow)
g.ellipse((255,220,835,800), fill=(161,145,255,80))
glow = glow.filter(ImageFilter.GaussianBlur(94))
canvas = Image.alpha_composite(canvas, glow)

# The central icon: a bright moon transitioning into sun-ray details.
symbol = Image.new('RGBA', (S,S), (0,0,0,0))
draw = ImageDraw.Draw(symbol)
# Crescent mask, offset subtractive ellipse.
moon_mask = Image.new('L',(S,S),0)
m = ImageDraw.Draw(moon_mask)
m.ellipse((270,267,746,743), fill=255)
m.ellipse((448,196,874,620), fill=0)
moon_light = Image.new('RGBA', (S,S), (251,248,255,255))
symbol.paste(moon_light, (0,0), moon_mask)
# Deliberate sparkle points, not a literal OS icon.
for cx,cy,r in [(741,304,26),(784,504,13),(654,207,10)]:
    color=(219,208,255,255)
    draw = ImageDraw.Draw(symbol)
    draw.line((cx-r,cy,cx+r,cy), fill=color, width=max(7,r//2), joint='curve')
    draw.line((cx,cy-r,cx,cy+r), fill=color, width=max(7,r//2), joint='curve')
    draw.ellipse((cx-4,cy-4,cx+4,cy+4),fill=(255,255,255,255))
canvas = Image.alpha_composite(canvas,symbol)

# Subtle bevel highlight and edge.
edge = ImageDraw.Draw(canvas)
edge.rounded_rectangle((45,45,979,979), radius=224, outline=(202,196,255,44), width=7)

out = canvas.resize((512,512), Image.Resampling.LANCZOS)
out.save(ASSETS / 'themeflip.png')
# ICO uses multiple icon sizes with correct Windows resource lookup.
out.save(ASSETS / 'themeflip.ico', sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
print('Exported ThemeFlip PNG and multi-size ICO')
