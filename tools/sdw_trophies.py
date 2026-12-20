"""The PS Vita trophy pack: vita/sce_sys/trophy/NPWR97471_00/TROPHY.TRP, for the NoTrpDrm plugin (Rinnegatamante),
which lets the system take an unsigned pack. The pictures are drawn here (badges, no game art), so the pack can be
published with the port.

    python tools/sdw_trophies.py                 -> writes the pack (then rebuild the .vpk)
    python tools/sdw_trophies.py --check <TRP>    -> lists a pack's files and checks its SHA-1

The container is written in the layout of withLogic's Vita TRP Builder: an unencrypted version-2 TRP: a 0x40 header (magic DC A2 4D 00, version, size, count, entry size
0x40, the SHA-1 of the whole file at 0x1c), 0x40-byte entries (name, offset, size, kind 1 for .SFM), the files padded
to 16 bytes: TROPCONF.SFM, TROP.SFM, ICON0.PNG (320 x 176), TROPnnn.PNG (240 x 240). The ids are those of
src/engine/trophies.cpp and must stay in this order."""
import hashlib
import io
import os
import struct
import sys
from xml.sax.saxutils import escape

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMM_ID = "NPWR97471"  # (97470 until 2026-12-20: a Vita kept a broken record of it; made up, not a PSN title's; src/platform/vita/trophy_vita.cpp uses the same)
TITLE = "Sheep, Dog 'n' Wolf"
DETAIL = "Sheep, Dog 'n' Wolf, ported to the PS Vita."

# (grade, name, detail, picture's mark) - the order is the trophy ids (src/engine/trophies.cpp)
TROPHIES = [
    ("P", "Master Sheep Thief", "Earn every other trophy.", "P"),
    ("B", "Welcome to ACME", "Finish the ACME Training Zone.", "0"),
    ("B", "First Steal", "Finish Level 1.", "1"),
    ("S", "Halfway There", "Finish Level 7.", "7"),
    ("G", "The Last Sheep", "Finish Level 14.", "14"),
    ("G", "Lost in Space", "Finish Planet X.", "X"),
    ("S", "Secret Passage", "Finish the secret level B1.", "B1"),
    ("S", "Another Secret", "Finish the secret level B2.", "B2"),
    ("S", "Against the Clock", "Beat 5 bonus clocks.", "5"),
    ("G", "Master of Time", "Beat all 16 bonus clocks.", "16"),
    ("B", "Bushwhacker", "Hide in a bush.", "Bu"),
    ("B", "Wolf in Sheep's Clothing", "Wear the sheep costume.", "Sh"),
    ("B", "What's Up, Doc?", "Wear the rabbit costume.", "Ra"),
    ("B", "Spooky", "Wear the ghost costume.", "Gh"),
    ("B", "Lift-Off", "Ride a rocket.", "Ro"),
    ("B", "Patron of the Arts", "Buy something in the bonus shop.", "$"),
    ("S", "Big Spender", "Buy everything in the bonus shop.", "$$"),
    ("B", "That's All, Folks!", "Watch the credits.", "End"),
    ("S", "Outran Gossamer", "Beat Gossamer at the end of Level 10.", "Go"),
    ("B", "Back to School", "Return to the ACME Training Zone after finishing it.", "0+"),
]

COLOURS = {"P": ((150, 170, 205), (230, 236, 248)), "G": ((190, 140, 20), (255, 220, 90)),
           "S": ((125, 130, 140), (225, 228, 235)), "B": ((130, 75, 35), (225, 150, 90))}


def font(size):
    for f in ("arialbd.ttf", "C:/Windows/Fonts/arialbd.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, size)
        except OSError:
            pass
    return ImageFont.load_default()


def badge(grade, mark):
    dark, light = COLOURS[grade]
    im = Image.new("RGB", (240, 240), (24, 28, 40))
    d = ImageDraw.Draw(im)
    for r in range(110, 0, -1):  # a round medal, lighter towards the middle
        t = r / 110
        c = tuple(int(light[k] * (1 - t) + dark[k] * t) for k in range(3))
        d.ellipse([120 - r, 120 - r, 120 + r, 120 + r], fill=c)
    d.ellipse([10, 10, 230, 230], outline=(255, 255, 255), width=4)
    f = font(96 if len(mark) <= 2 else 64)
    w, h = d.textbbox((0, 0), mark, font=f)[2:]
    d.text((120 - w / 2 + 3, 115 - h / 2 + 3), mark, font=f, fill=(0, 0, 0))
    d.text((120 - w / 2, 115 - h / 2), mark, font=f, fill=(255, 255, 255))
    return im


def icon0():
    im = Image.new("RGB", (320, 176), (40, 90, 40))
    d = ImageDraw.Draw(im)
    for y in range(176):
        d.line([(0, y), (320, y)], fill=(40 + y // 3, 110 - y // 4, 160 - y // 2))
    for i, line in enumerate(("Sheep, Dog", "'n' Wolf")):
        f = font(40)
        w = d.textbbox((0, 0), line, font=f)[2]
        d.text((160 - w / 2 + 2, 38 + i * 52 + 2), line, font=f, fill=(0, 0, 0))
        d.text((160 - w / 2, 38 + i * 52), line, font=f, fill=(255, 230, 120))
    return im


def png(im):
    b = io.BytesIO()
    im.save(b, "PNG")
    return b.getvalue()


def pad16(n):
    return (16 - n % 16) % 16


def build_trp(files):
    count = len(files)
    off = 0x40 + 0x40 * count
    entries, data = [], []
    for name, b in files:
        kind = 1 if name.upper().endswith(".SFM") else 0
        entries.append(name.encode("ascii").ljust(32, b"\0") + struct.pack(">QQI12x", off, len(b), kind))
        data.append(b + b"\0" * pad16(len(b)))
        off += len(b) + pad16(len(b))
    head = struct.pack(">4sIQIII", bytes.fromhex("dca24d00"), 2, off, count, 0x40, 0) + b"\0" * 36
    out = bytearray(head + b"".join(entries) + b"".join(data))
    out[0x1c:0x30] = hashlib.sha1(bytes(out)).digest()
    return bytes(out)


def read_trp(b):
    magic, ver, size, count, esize, _dev = struct.unpack_from(">4sIQIII", b, 0)
    assert magic == bytes.fromhex("dca24d00"), "not a TRP"
    files = []
    for i in range(count):
        e = b[0x40 + i * esize:0x40 + (i + 1) * esize]
        off, n, kind = struct.unpack_from(">QQI", e, 32)
        files.append((e[:32].rstrip(b"\0").decode(), off, n, kind))
    z = bytearray(b)
    z[0x1c:0x30] = bytes(20)
    return ver, size, files, hashlib.sha1(bytes(z)).digest() == b[0x1c:0x30]


SIGNATURE = "<!--Sce-Np-Trophy-Signature: " + "x" * 320 + "-->\n"


def sfm(with_text):
    lines = [SIGNATURE, '<trophyconf version="1.1" platform="psp2" policy="large">\n',
             "  <npcommid>%s_00</npcommid>\n" % COMM_ID, "  <trophyset-version>01.03</trophyset-version>\n",
             '  <parental-level license-area="default">0</parental-level>\n']
    if with_text:
        lines += ["  <title-name>%s</title-name>\n" % escape(TITLE), "  <title-detail>%s</title-detail>\n" % escape(DETAIL)]
    for i, (g, name, detail, _m) in enumerate(TROPHIES):
        a = '  <trophy id="%03d" hidden="no" ttype="%s" pid="%s"' % (i, g, "-1" if g == "P" else "000")
        if with_text:
            lines.append(a + ">\n    <name>%s</name>\n    <detail>%s</detail>\n  </trophy>\n" % (escape(name), escape(detail)))
        else:
            lines.append(a + " />\n")
    lines.append("</trophyconf>\n")
    return "".join(lines).encode("utf-8")


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--check":
        b = open(sys.argv[2], "rb").read()
        ver, size, files, ok = read_trp(b)
        print("version %d, %d bytes (header says %d), SHA-1 %s" % (ver, len(b), size, "right" if ok else "WRONG"))
        for name, off, n, kind in files:
            print("  %-14s at %7d, %7d bytes, kind %d" % (name, off, n, kind))
        return
    pics = [("ICON0.PNG", png(icon0()))] + [("TROP%03d.PNG" % i, png(badge(g, m))) for i, (g, _n, _d, m) in enumerate(TROPHIES)]
    files = [("TROPCONF.SFM", sfm(False)), ("TROP.SFM", sfm(True))] + pics
    path = os.path.join(ROOT, "vita", "sce_sys", "trophy", COMM_ID + "_00", "TROPHY.TRP")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    b = build_trp(files)
    open(path, "wb").write(b)
    assert read_trp(b)[3]
    print(path, len(b), "bytes,", len(TROPHIES), "trophies")


if __name__ == "__main__":
    main()
