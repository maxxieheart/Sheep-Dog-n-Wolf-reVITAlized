"""The trophy pack with pictures from YOUR copy of the game: the bonus gallery's artwork (Bonus/*.sdw, JPEG pictures
inside), framed in the trophy's colour. The result goes to vita/local/trophy/TROPHY.TRP, which is never committed
(.gitignore) and which the Vita build (vita/vita.cmake) uses instead of the drawn-badge pack when it is there.

    python tools/sdw_trophies_art.py <game folder, the one with Bonus/>     -> then rebuild the .vpk"""
import io
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sdw_trophies as T

# per trophy (same order as sdw_trophies.TROPHIES): (gallery file, picture number in it, square crop in its 512 x 480)
ART = [
    ("Color", 8, (36, 20, 476, 460)),   # Master Sheep Thief: the farmer, the sheep and Ralph
    ("Decor", 1, (56, 30, 476, 450)),   # Welcome to ACME: ACME town
    ("Decor", 5, (46, 30, 466, 450)),   # First Steal: the first meadow, a sheep and the mailbox
    ("Decor", 10, (56, 30, 476, 450)),  # Halfway There
    ("Decor", 16, (56, 30, 476, 450)),  # The Last Sheep
    ("Color", 16, (56, 30, 476, 450)),  # Lost in Space: Marvin
    ("Decor", 6, (56, 30, 476, 450)),   # Secret Passage
    ("Decor", 8, (56, 30, 476, 450)),   # Another Secret
    ("Decor", 4, (56, 30, 476, 450)),   # Against the Clock
    ("Decor", 13, (56, 30, 476, 450)),  # Master of Time
    ("Decor", 9, (56, 30, 476, 450)),   # Bushwhacker
    ("Story", 14, (40, 30, 470, 460)),  # Wolf in Sheep's Clothing (storyboard: Ralph among the sheep)
    ("Story", 15, (40, 30, 470, 460)),  # What's Up, Doc?
    ("Color", 2, (100, 20, 420, 340)),  # Spooky: the ghost
    ("Color", 15, (56, 30, 476, 450)),  # Lift-Off: the rocket
    ("Color", 6, (30, 60, 380, 410)),   # Patron of the Arts: Elmer's painting
    ("Color", 11, (56, 30, 476, 450)),  # Big Spender
    ("Color", 0, (36, 20, 476, 460)),   # That's All, Folks!: Ralph and the Road Runner
    ("Decor", 11, (56, 30, 476, 450)),  # Outran Gossamer
    ("Decor", 2, (36, 30, 476, 470)),   # Back to School: Ralph's den
]
ICON = ("Decor", 5, (30, 60, 482, 309))  # 320 x 176 shape


def gallery(game, name):
    """the JPEG pictures inside Bonus/<name>.sdw, in order"""
    d = open(os.path.join(game, "Bonus", name + ".sdw"), "rb").read()
    pics, i = [], 0
    while True:
        s = d.find(b"\xff\xd8\xff", i)
        if s < 0:
            return pics
        e = d.find(b"\xff\xd9", s)
        while e > 0:
            try:
                im = Image.open(io.BytesIO(d[s:e + 2]))
                im.load()
                break
            except Exception:
                e = d.find(b"\xff\xd9", e + 2)
        if e < 0:
            return pics
        pics.append(im.convert("RGB"))
        i = e + 2


def framed(pic, grade):
    dark, light = T.COLOURS[grade]
    im = pic.resize((240, 240), Image.LANCZOS)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 239, 239], outline=dark, width=10)
    d.rectangle([4, 4, 235, 235], outline=light, width=3)
    return im


def main():
    game = sys.argv[1]
    cache = {}
    def pick(name, n, box):
        if name not in cache:
            cache[name] = gallery(game, name)
        return cache[name][n].crop(box)
    pics = [("ICON0.PNG", T.png(pick(*ICON).resize((320, 176), Image.LANCZOS)))]
    for i, ((g, _n, _d, _m), art) in enumerate(zip(T.TROPHIES, ART)):
        pics.append(("TROP%03d.PNG" % i, T.png(framed(pick(*art), g))))
    files = [("TROPCONF.SFM", T.sfm(False)), ("TROP.SFM", T.sfm(True))] + pics
    path = os.path.join(T.ROOT, "vita", "local", "trophy", "TROPHY.TRP")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    b = T.build_trp(files)
    open(path, "wb").write(b)
    assert T.read_trp(b)[3]
    print(path, len(b), "bytes")
    if len(sys.argv) > 2:  # a preview sheet of all pictures
        sheet = Image.new("RGB", (5 * 240, 4 * 240))
        for i, (_name, data) in enumerate(pics[1:]):
            sheet.paste(Image.open(io.BytesIO(data)), ((i % 5) * 240, (i // 5) * 240))
        sheet.save(sys.argv[2])


if __name__ == "__main__":
    main()
