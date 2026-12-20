"""Makes the sharper font: the game's font.png (256 x 224, 16 x 14 cells of 16 x 16, as a language pack's font/ has it)
drawn 4 times larger (1024 x 896) with Scale2x (EPX) twice, the pixel-art enlarger: diagonal edges are smoothed into
finer steps and the letters' own colours stay as they are, with no blur.

    python tools/font_hd.py <font.png> <output font.png>"""
import sys
from PIL import Image


def scale2x(im):
    w, h = im.size
    p = im.load()
    out = Image.new(im.mode, (w * 2, h * 2))
    o = out.load()
    for y in range(h):
        for x in range(w):
            E = p[x, y]
            B = p[x, y - 1] if y > 0 else E
            H = p[x, y + 1] if y < h - 1 else E
            D = p[x - 1, y] if x > 0 else E
            F = p[x + 1, y] if x < w - 1 else E
            if B != H and D != F:
                e0 = D if D == B else E
                e1 = F if B == F else E
                e2 = D if D == H else E
                e3 = F if H == F else E
            else:
                e0 = e1 = e2 = e3 = E
            o[2 * x, 2 * y], o[2 * x + 1, 2 * y], o[2 * x, 2 * y + 1], o[2 * x + 1, 2 * y + 1] = e0, e1, e2, e3
    return out


src = Image.open(sys.argv[1]).convert('RGBA')
# fully transparent pixels made one colour, so they compare equal
px = src.load()
for y in range(src.height):
    for x in range(src.width):
        if px[x, y][3] == 0:
            px[x, y] = (0, 0, 0, 0)
out = scale2x(scale2x(src))
out.save(sys.argv[2])
print('wrote', sys.argv[2], out.size)
