"""Sheep, Dog 'n' Wolf for the PS Vita - installer: makes the Vita's data folder (ux0:data/sheepdogwolf) from the
player's OWN copies of the game. Nothing of the game is inside this program.

    SheepDogWolfVitaInstaller.exe            a window: choose your game, press Make
    python vita/installer/sdw_installer.py --pc <folder or disc image> --out <folder>
           [--pal <PS1 Europe disc image>] [--usa <PS1 USA disc image>]
           [--vpk <the downloaded SheepD3D.vpk>]
           [--no-movies] [--no-languages] [--no-font] [--no-acme] [--ffmpeg <ffmpeg.exe>] [--tools <folder>]
                                                                       (the same without a window)

What it makes, in <folder>:
    sheepdogwolf\\                 -> ux0:data/sheepdogwolf
        Levels Musics Voices References Bonus     the PC game's data (the PC CD, or a folder with the game)
        Levels/Demos/*.mp4         the intro and credits movies (.BVS, Indeo 5) as H.264 + AAC, with FFmpeg
        environment.txt            the Vita settings, at their defaults (src/platform/vita/platform_vita.cpp)
        Languages/{Francais,Deutsch,Nederlands}   from a PS1 Europe disc (optional): text and voices
        Font/                      from a PS1 Europe disc (optional): the sharper letters (Scale2x twice)
        Mods/AcmeTraining          from a PS1 USA disc (optional): the PlayStation hub's ACME training box
    SheepD3D.vpk                   with --vpk (optional): a personal copy of the downloaded one, with trophy pictures
                                   from the game's bonus gallery (Bonus/*.sdw) and its desert arch as the LiveArea
    READ ME - how to copy.txt

The PS1 parts use two of Rewooled's own tools, built from this repository: langtool.exe (tools/langtool.cpp: the
launcher's disc install and Language Export) and psxdav_convert.exe (tools/psxdav_convert.cpp). FFmpeg is the one the
player gives, one found on the PC, or the official build from github.com/BtbN/FFmpeg-Builds (GPL), downloaded only
when the movies are wanted and none is found.

Made into one program with PyInstaller (vita/installer/build_installer.ps1). Python's own library, Pillow (for the
two pictures it redraws) and one open font (fonts/, SIL Open Font License).
"""
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
import traceback
import urllib.error
import urllib.request
import zipfile

if getattr(sys, "frozen", False):                       # (inside the PyInstaller program: its files are unpacked here)
    BASE = sys._MEIPASS
    HERE = os.path.dirname(sys.executable)
else:
    BASE = HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, BASE)
if not getattr(sys, "frozen", False):
    sys.path.insert(0, os.path.join(BASE, "..", "..", "tools"))
FONTS = os.path.join(BASE, "fonts")

import cdimage  # noqa: E402

VERSION = "1.0"
TITLE = "Sheep, Dog 'n' Wolf for PS Vita"
PC_EXE_SHA1 = {"ca39374d53ae0030c5bd8c90dda45465e446dfe3": "PAL (Europe) PC CD"}
PS1_PAL_BOOT = "SLES_028.95"        # Sheep, Dog 'n' Wolf (Europe) (En,Fr,De,Es,It,Nl)
PS1_USA_BOOT = "SLUS_013.69"        # Looney Tunes: Sheep Raider (USA)
DATA_DIRS = ("Levels", "Musics", "Voices", "References", "Bonus")
NEEDED = ("Levels/Scene", "Levels/Demos", "Musics", "Voices", "References")
FFMPEG_ZIP = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip"
USER_AGENT = "SDWVitaInstaller/" + VERSION
# the PS1 Europe disc's voice channels follow the game's text blocks: 0 French ... 4 German, 5 Dutch
PACKS = ((0, "Francais", "Fran\u00e7ais", None), (4, "Deutsch", "Deutsch", ("ch04_unknown", "german")),
         (5, "Nederlands", "Nederlands", ("ch05_unknown", "dutch")))

ENVIRONMENT_TXT = """\
# Settings for Sheep, Dog n Wolf on the PS Vita. One NAME=value per line; # starts a comment.

# The speed overlay (frame times): hidden at the start (0). Select + L + R shows or hides it while you play.
# Set to 1 to have it shown from the start.
SDW_PERF_OVERLAY=0

# Processor speed in MHz: 444 (fastest, the default) or 333 (the Vita's normal speed: longer battery life).
SDW_CPU_MHZ=444

# Graphics chip speed in MHz: 222 (fastest, the default), 166 or 111 (longer battery life).
SDW_GPU_MHZ=222

# Circle as the game's Cross and Cross as its Circle (Japanese layout): set to 1
SDW_SWAP_CROSS=0

# Extra options, e.g. start straight in a level: SDW_ARGS="--level=3"
# SDW_ARGS=

# Keep Ralph further from walls, so less of him goes into them: his collision box this many percent wider.
# 0 = the original game. Try 20-50. Too wide can make narrow gaps or tight jumps harder; set back to 0 if so.
SDW_WALL_MARGIN=0
"""

ACME_MOD_TXT = """\
AcmeTraining: the ACME training box of the PlayStation (USA) hub, brought to the PC hub: the box itself and its floor
markings (from the PS1 hub's level file, textures converted), and the hub door to Level 0 that the PS1 has inside it.
"""

ACME_SCENE_TXT = """\
# The PlayStation hub (SCENE.WAR, USA) has a door to Level 0 (the ACME Training Zone) at (-736, 0, 1704), which the
# game never draws (DoorLevel::Render skips level 0), inside a box the PS1 hub has as scenery (resources 301, 133, 143,
# in level coordinates). Here: those three pieces, imported (models/ps1scene is the PS1 file with their type made 0x43,
# and its .DAV converted to the PC layout), each shown by a copy of a plain scenery object (MiscStatic, Lvl-03 114);
# the box's points are moved to its centre (-733, 1740), where it stands, and it has the solid box the PS1 hub's ground
# gives it (x -920..-545, 312 high, z 1718..1934: the door stands just in front of it; the PC hub's
# ground has no collision for it); the floor markings stay at the origin. And a copy of hub door 16 set to Level 0.
import acmebox from mod:models/ps1scene 301
import acmemark1 from mod:models/ps1scene 133
import acmemark2 from mod:models/ps1scene 143
new box from Lvl-03 114
box model acmebox
box pos -733 0 1740
box rot 0 0 0
new mark1 from Lvl-03 114
mark1 model acmemark1
mark1 pos 0 0 0
mark1 rot 0 0 0
new mark2 from Lvl-03 114
mark2 model acmemark2
mark2 pos 0 0 0
mark2 rot 0 0 0
new door0 from 16
door0 prop LEVELNUMBER 0
door0 pos -736 0 1704
door0 rot 0 0 0
"""

README_TXT = """\
Sheep, Dog 'n' Wolf for the PS Vita - your data folder
=======================================================

This folder was made by the installer from YOUR OWN copy of the game. It holds the game's files:
keep it to yourself, do not share it.

How to copy it to the Vita
--------------------------
1. Connect the Vita to the PC (VitaShell: press SELECT for FTP, or START > USB for a USB cable).
2. Copy the folder "sheepdogwolf" (the one beside this file) into ux0:data/
   so that you have ux0:data/sheepdogwolf/Levels, ux0:data/sheepdogwolf/Musics and so on.
   (If you already have ux0:data/sheepdogwolf, copy over it: your saves and settings are kept,
   except environment.txt, which is replaced only if you copy this one over it.)
%s
What is inside
--------------
%s

The settings (processor speed, button layout, ...) are in sheepdogwolf/environment.txt:
open it with Notepad, every setting is explained there.
"""


PLAIN_VPK_README = """\
3. Install SheepD3D.vpk (the download) with VitaShell, if you have not yet, and start the game from its bubble.
   (Optional: give the installer the downloaded SheepD3D.vpk too, and it makes your own copy with trophy pictures
   and a LiveArea from your game. Install that one instead, before the first start of the game.)
"""

VPK_README = """\
3. Install the SheepD3D.vpk that is BESIDE THIS FILE with VitaShell (copy it to ux0: first), INSTEAD of the
   downloaded one. It is the same game, with your own pictures: the trophies show artwork from the game's bonus
   gallery, and the screen after tapping the bubble (the LiveArea) shows the game's desert arch.

   IMPORTANT, about the trophies: install it BEFORE you start the game for the first time. The first start
   sets up the trophy list on the Vita, with the pictures of the VPK installed then (medals in the downloaded
   one, artwork in this one), and they cannot be changed afterwards: installing the other VPK later does not
   change them, and never delete the trophy folders in ur0:user/00/trophy to try (the Vita then refuses the
   trophies for good, "data is corrupt"). If you already played with the downloaded VPK, keep it (or install
   this one only for the LiveArea picture: the trophies keep their medals).
   This VPK holds pictures from your game: keep it to yourself, like the folder.
"""


class Stop(Exception):
    """a problem the player can fix: shown as it is, without a trace"""


# ---- the player's game: a folder or a disc image, read the same way

class Source:
    """files of a game folder or a CD image: name (upper case) -> (name as stored, size)"""

    def __init__(self, path, root_hint=None):
        self.path, self.img, self.root = path, None, None
        self.files = {}
        if os.path.isdir(path):
            self.root = self._find_root(path, root_hint)
            for top, _, names in os.walk(self.root):
                for n in names:
                    full = os.path.join(top, n)
                    rel = os.path.relpath(full, self.root).replace("\\", "/")
                    self.files[rel.upper()] = (rel, os.path.getsize(full))
        else:
            try:
                self.img = cdimage.CdImage(path)
            except cdimage.NotAnImage as e:
                raise Stop(str(e))
            except OSError as e:
                raise Stop("%s cannot be read (%s)." % (os.path.basename(path), e))
            for k, (name, _, size) in self.img.files.items():
                self.files[k] = (name, size)

    @staticmethod
    def _find_root(path, hint):
        """the folder that has the game in it: the one chosen, or one inside it (e.g. the CD's copy in a subfolder)"""
        def ok(p):
            try:
                names = {n.upper() for n in os.listdir(p)}
            except OSError:
                return False
            return (hint or "LEVELS") in names
        if ok(path):
            return path
        for top, dirs, _ in os.walk(path):
            if top[len(path):].count(os.sep) >= 3:
                dirs[:] = []
                continue
            for d in dirs:
                if ok(os.path.join(top, d)):
                    return os.path.join(top, d)
        return path

    def has(self, name):
        n = name.upper()
        return n in self.files or any(k.startswith(n + "/") for k in self.files)

    def name(self, name):
        return self.files[name.upper()][0]

    def size(self, name):
        return self.files[name.upper()][1]

    def under(self, folder):
        pre = folder.upper().rstrip("/") + "/"
        return sorted(v[0] for k, v in self.files.items() if k.startswith(pre))

    def read(self, name):
        if self.img:
            return self.img.read(name)
        with open(os.path.join(self.root, self.name(name)), "rb") as f:
            return f.read()

    def copy(self, name, dst, progress=None):
        if self.img:
            with open(dst + ".part", "wb") as o:
                for b in self.img.chunks(name):
                    o.write(b)
                    if progress:
                        progress(len(b))
            os.replace(dst + ".part", dst)
        else:
            shutil.copyfile(os.path.join(self.root, self.name(name)), dst)
            if progress:
                progress(self.size(name))

    def close(self):
        if self.img:
            self.img.close()


def ps1_boot(path):
    """the program a PlayStation disc starts (SYSTEM.CNF's BOOT line), e.g. SLES_028.95; '' if none"""
    img = cdimage.CdImage(path)
    try:
        if not img.has("SYSTEM.CNF"):
            return ""
        m = re.search(rb"BOOT\s*=\s*cdrom:\\?([A-Z0-9_.]+)", img.read("SYSTEM.CNF"), re.I)
        return m.group(1).decode() if m else ""
    finally:
        img.close()


def disc_bin(path):
    """a .cue's data file; a .bin or .iso as it is"""
    return cdimage.bin_of_cue(path) if path.lower().endswith(".cue") else path


def check_pc(path):
    """(True/False, short text) for the window's badge"""
    src = Source(path)
    try:
        missing = [n for n in NEEDED if not src.has(n)]
        if missing:
            return False, "no %s in it" % missing[0]
        exe = next((k for k in src.files if k.endswith("SHEEPD3D.EXE")), None)
        if exe:
            sha = hashlib.sha1(src.read(exe)).hexdigest()
            if sha in PC_EXE_SHA1:
                return True, PC_EXE_SHA1[sha]
        return True, "the game's files found"
    finally:
        src.close()


# ---- the two pictures it redraws (tools/ps1_wheel_picture.py and tools/font_hd.py of the port)

def wheel_picture(src_path, dst_path):
    """a PS1 language-wheel slice (128 x 128, 60-degree wedge) in the PC wheel's shape (180 x 124, 90 degrees)"""
    import math
    from PIL import Image
    src = Image.open(src_path).convert("RGBA")
    sw, sh = src.size
    W, H = 180, 124
    ax, ay = W / 2, 0.0
    R_pc = math.hypot(90, 90)
    sx0, sy0 = sw / 2, 0.0
    R_ps = float(sh)
    half = math.radians(30) - 0.02
    out = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    px, sp = out.load(), src.load()
    for y in range(H):
        for x in range(W):
            dx, dy = x + 0.5 - ax, y + 0.5 - ay
            a = max(-half, min(half, math.atan2(dx, dy)))
            r = min(math.hypot(dx, dy) / R_pc, 0.995)
            for _ in range(12):     # (the PS1 picture's blue background beyond its wedge: step inwards to its art)
                u = sx0 + r * R_ps * math.sin(a)
                v = sy0 + r * R_ps * math.cos(a)
                c = sp[max(0, min(sw - 1, int(u))), max(0, min(sh - 1, int(v)))]
                if not (c[2] > 180 and c[0] < 60 and c[1] < 60):
                    break
                r *= 0.97
                a *= 0.97
            px[x, y] = c
    out.save(dst_path)


def _scale2x(im):
    from PIL import Image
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


def font_hd(src_path, dst_path):
    """the game's font.png (256 x 224) four times larger with Scale2x (EPX) twice: no blur, the letters' colours kept"""
    from PIL import Image
    src = Image.open(src_path).convert("RGBA")
    px = src.load()
    for y in range(src.height):
        for x in range(src.width):
            if px[x, y][3] == 0:
                px[x, y] = (0, 0, 0, 0)
    _scale2x(_scale2x(src)).save(dst_path)


# ---- the ACME training box: the PS1 USA hub's file made into a mod model (Mods wiki page, 4.8)

def acme_war(data):
    d = bytearray(data)

    def entry(n):
        return struct.unpack_from("<I", d, 0x10 + 4 * n)[0]
    for n in (301, 133, 143):                   # the three pieces' type: plain scenery (0x0B) -> importable (0x43)
        e = entry(n)
        if e >> 24 != 0x0B:
            raise Stop("The PS1 USA disc's hub (SCENE.WAR) is not as expected (resource %d). Is it the USA disc?" % n)
        struct.pack_into("<I", d, 0x10 + 4 * n, (e & 0xFFFFFF) | 0x43000000)
    rec = entry(301) & 0xFFFFFF                  # the box: its points moved to its own centre (-733, 1740)
    points, count = struct.unpack_from("<I", d, rec)[0], struct.unpack_from("<H", d, rec + 8)[0]
    for i in range(count):
        x, y, z = struct.unpack_from("<3h", d, points + 8 * i)
        struct.pack_into("<3h", d, points + 8 * i, x + 733, y, z - 1740)
    while len(d) % 4:
        d.append(0)
    struct.pack_into("<I", d, rec + 12, len(d))  # and a solid box list (the PS1 hub's own collision for it)
    d += struct.pack("<II6h", 1, 0, -187, -312, -22, 188, 0, 194)
    return bytes(d)


# ---- downloads (FFmpeg only)

def fetch(url, dst, progress=None):
    """to a file; Windows' curl.exe when Python's SSL cannot check the server (missing intermediate certificates)"""
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            total = int(r.headers.get("Content-Length") or 0)
            got = 0
            with open(dst + ".part", "wb") as o:
                while True:
                    chunk = r.read(1 << 16)
                    if not chunk:
                        break
                    o.write(chunk)
                    got += len(chunk)
                    if progress:
                        progress(got, total)
        os.replace(dst + ".part", dst)
        return dst
    except urllib.error.HTTPError as e:
        raise Stop("Download failed (%s): %s" % (e.code, url))
    except (urllib.error.URLError, TimeoutError, OSError) as e:
        curl = shutil.which("curl.exe") or shutil.which("curl")
        if curl:
            p = subprocess.Popen([curl, "-L", "-f", "-sS", "-A", USER_AGENT, "-o", dst + ".part", url],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, creationflags=NO_WINDOW)
            while p.poll() is None:
                time.sleep(0.5)
                if progress and os.path.isfile(dst + ".part"):
                    progress(os.path.getsize(dst + ".part"), 0)
            if p.returncode == 0:
                os.replace(dst + ".part", dst)
                return dst
        raise Stop("No connection to %s (%s). Check the internet connection, give an ffmpeg.exe, or untick the movies." %
                   (url.split("/")[2], getattr(e, "reason", e)))


NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def cache_dir():
    d = os.path.join(os.environ.get("LOCALAPPDATA") or os.path.expanduser("~"), "SheepDogWolfVitaInstaller")
    os.makedirs(d, exist_ok=True)
    return d


def ffmpeg_ok(exe):
    """an FFmpeg that can read the movies (Indeo 5, MS ADPCM) and write H.264"""
    try:
        enc = subprocess.run([exe, "-hide_banner", "-encoders"], capture_output=True, timeout=30,
                             creationflags=NO_WINDOW).stdout
        dec = subprocess.run([exe, "-hide_banner", "-decoders"], capture_output=True, timeout=30,
                             creationflags=NO_WINDOW).stdout
    except (OSError, subprocess.SubprocessError):
        return False
    return b"libx264" in enc and b"indeo5" in dec and b"adpcm_ms" in dec


# ---- the work

class Installer:
    def __init__(self, pc, out, pal=None, usa=None, movies=True, languages=True, font=True, acme=True, ffmpeg=None,
                 tools=None, log=print, vpk=None, step=None, bar=None):
        self.pc_path, self.pal_path, self.usa_path = pc, pal, usa
        self.out = os.path.abspath(out)
        self.movies, self.languages, self.font, self.acme = movies, languages, font, acme
        self.ffmpeg, self.tools = ffmpeg, tools
        self.vpk = vpk
        self.log, self.step, self.bar = log, step or (lambda s: log("== " + s)), bar or (lambda f: None)
        self.cancelled = False
        self.made = []
        self.notes = []

    def check_cancel(self):
        if self.cancelled:
            raise Stop("Stopped. Press Make again to go on: what is already done is kept.")

    # progress: each part a share of the bar
    def part(self, share):
        self._p0 = getattr(self, "_p1", 0.0)
        self._p1 = self._p0 + share / self._total

    def progress(self, f):
        self.bar(self._p0 + (self._p1 - self._p0) * max(0.0, min(1.0, f)))

    def tool(self, name):
        for d in filter(None, (self.tools, BASE, os.path.join(BASE, "bin"), HERE,
                               os.path.join(BASE, "..", "..", "build", "Release"))):
            p = os.path.join(d, name)
            if os.path.isfile(p):
                return os.path.abspath(p)
        raise Stop("%s is missing (it should be inside the installer)." % name)

    def run_tool(self, args, on_line=None):
        p = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=NO_WINDOW)
        last = []
        for raw in p.stdout:
            line = raw.decode("utf-8", "replace").rstrip()
            last = (last + [line])[-8:]
            if on_line:
                on_line(line)
            if self.cancelled:
                p.kill()
        p.wait()
        self.check_cancel()
        if p.returncode:
            raise Stop("%s failed:\n%s" % (os.path.basename(args[0]), "\n".join(last)))

    def run(self):
        t0 = time.time()
        game = os.path.join(self.out, "sheepdogwolf")
        work = os.path.join(self.out, "_work")
        os.makedirs(game, exist_ok=True)
        os.makedirs(work, exist_ok=True)
        if self.pal_path and not (self.languages or self.font):
            self.pal_path = None
        if self.usa_path and not self.acme:
            self.usa_path = None
        self._total = 50 + (25 if self.movies else 0) + (40 if self.pal_path else 0) + (3 if self.usa_path else 0) + (3 if self.vpk else 0)

        self.step("Checking your game")
        src = Source(self.pc_path)
        missing = [n for n in NEEDED if not src.has(n)]
        if missing:
            raise Stop("This is not the PC game: there is no %s in %s.\nChoose the PC CD (its image or the CD drive) or "
                       "the folder the game is in." % (missing[0], self.pc_path))
        exe = next((k for k in src.files if k.endswith("SHEEPD3D.EXE")), None)
        sha = hashlib.sha1(src.read(exe)).hexdigest() if exe else ""
        if sha in PC_EXE_SHA1:
            self.log("PC game: %s (the version the port was made with)." % PC_EXE_SHA1[sha])
        else:
            self.log("PC game: not the PAL CD the port was tested with%s; its files are used as they are." %
                     ("" if exe else " (no SheepD3D.exe)"))
        for name, kind in ((self.pal_path, PS1_PAL_BOOT), (self.usa_path, PS1_USA_BOOT)):
            if name:
                boot = ps1_boot(name)
                if boot.upper() != kind:
                    raise Stop("%s is not the %s disc (it starts %s; that disc starts %s)." % (
                        os.path.basename(name), "PS1 Europe" if kind == PS1_PAL_BOOT else "PS1 USA",
                        boot or "nothing", kind))

        self.copy_game(src, game)
        src.close()
        if self.movies:
            self.make_movies(game, work)
        if self.pal_path:
            self.make_languages(game, work)
        if self.usa_path:
            self.make_acme(game, work)
        if self.vpk:
            self.make_vpk(game)

        self.part(0.0001)
        self.step("Writing the settings and the read-me")
        env = os.path.join(game, "environment.txt")
        if os.path.isfile(env):
            self.log("environment.txt is already there: kept as it is.")
        else:
            with open(env, "w", encoding="utf-8", newline="\n") as f:
                f.write(ENVIRONMENT_TXT)
        with open(os.path.join(self.out, "READ ME - how to copy.txt"), "w", encoding="utf-8") as f:
            f.write(README_TXT % (VPK_README if self.vpk else PLAIN_VPK_README, "\n".join("- " + m for m in self.made)))
        shutil.rmtree(work, ignore_errors=True)
        self.bar(1.0)
        self.log("Done in %d min %02d s." % divmod(int(time.time() - t0), 60))
        for n in self.notes:
            self.log("Note: " + n)

    # -- the PC game's data
    def copy_game(self, src, game):
        self.part(50)
        self.step("Copying the game's files")
        names = [n for d in DATA_DIRS for n in src.under(d)]
        total = sum(src.size(n) for n in names) or 1
        done = [0]

        def moved(n):
            done[0] += n
            self.progress(done[0] / total)
        copied = kept = 0
        for n in names:
            self.check_cancel()
            # (a stray space before the extension: the Brazilian "cin_lvl_17_ob03a .wav", which the game asks for
            #  without it)
            fixed = re.sub(r"\s+(\.[^./]+)$", r"\1", n)
            if fixed != n:
                self.log("Renamed %s -> %s" % (n, os.path.basename(fixed)))
            dst = os.path.join(game, *fixed.split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            if os.path.isfile(dst) and os.path.getsize(dst) == src.size(n):
                kept += 1
                moved(src.size(n))
                continue
            src.copy(n, dst, moved)
            copied += 1
        self.log("%d files copied%s." % (copied, " (%d already there)" % kept if kept else ""))
        self.made.append("the game's data: Levels, Musics, Voices, References, Bonus (%d files)" % len(names))

    # -- the movies
    def find_ffmpeg(self, work):
        tried = []
        for p in filter(None, (self.ffmpeg, os.path.join(HERE, "ffmpeg.exe"), os.path.join(cache_dir(), "ffmpeg.exe"),
                               shutil.which("ffmpeg"))):
            if p in tried or not os.path.isfile(p):
                continue
            tried.append(p)
            if ffmpeg_ok(p):
                return p
            self.log("%s cannot convert the movies (it needs libx264 and the Indeo 5 decoder): not used." % p)
        self.step("Downloading FFmpeg (once: about 200 MB)")
        zpath = os.path.join(work, "ffmpeg.zip")
        fetch(FFMPEG_ZIP, zpath, lambda got, total: self.progress(0.5 * got / total if total else 0.2))
        with zipfile.ZipFile(zpath) as z:
            names = [n for n in z.namelist() if n.endswith("/bin/ffmpeg.exe")]
            if not names:
                raise Stop("The FFmpeg download has no ffmpeg.exe in it.")
            dst = os.path.join(cache_dir(), "ffmpeg.exe")
            with z.open(names[0]) as i, open(dst + ".part", "wb") as o:
                shutil.copyfileobj(i, o)
            os.replace(dst + ".part", dst)
        os.remove(zpath)
        if not ffmpeg_ok(dst):
            raise Stop("The downloaded FFmpeg does not work on this PC.")
        return dst

    def make_movies(self, game, work):
        self.part(25)
        self.step("Converting the movies to MP4")
        demos = os.path.join(game, "Levels", "Demos")
        bvs = sorted(n for n in os.listdir(demos) if n.lower().endswith(".bvs")) if os.path.isdir(demos) else []
        if not bvs:
            self.notes.append("the game has no movies (Levels/Demos/*.BVS): none made.")
            return
        todo = [n for n in bvs if not os.path.isfile(os.path.join(demos, os.path.splitext(n)[0] + ".mp4"))]
        if not todo:
            self.log("The movies are already converted.")
            self.made.append("the movies as MP4 (Levels/Demos)")
            return
        ffmpeg = self.find_ffmpeg(work)
        self.log("FFmpeg: " + ffmpeg)
        sizes = {n: os.path.getsize(os.path.join(demos, n)) for n in todo}
        total, done = sum(sizes.values()), 0
        for n in todo:
            self.check_cancel()
            inp = os.path.join(demos, n)
            mp4 = os.path.join(demos, os.path.splitext(n)[0] + ".mp4")
            tmp = os.path.join(work, os.path.splitext(n)[0] + ".mp4")
            info = subprocess.run([ffmpeg, "-hide_banner", "-i", inp], capture_output=True, creationflags=NO_WINDOW).stderr
            m = re.search(rb"Duration: (\d+):(\d+):([\d.]+)", info)
            length = (int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))) if m else 0
            self.log("%s (%d s)" % (n, length))
            # (as the port's movies were made: H.264 Main 3.1, x264 "slow" at CRF 20, AAC 48 kHz stereo; the Vita's
            #  AvPlayer plays them)
            p = subprocess.Popen([ffmpeg, "-hide_banner", "-nostats", "-loglevel", "error", "-y", "-i", inp,
                                  "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-profile:v", "main",
                                  "-level", "3.1", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ar", "48000", "-ac", "2",
                                  "-progress", "pipe:1", tmp],
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=NO_WINDOW)
            for line in p.stdout:
                if line.startswith(b"out_time_us=") and length:
                    try:
                        t = int(line.split(b"=")[1]) / 1e6
                    except ValueError:
                        continue
                    self.progress((done + sizes[n] * min(1.0, t / length)) / total)
                if self.cancelled:
                    p.kill()
            err = p.stderr.read().decode(errors="replace")
            p.wait()
            self.check_cancel()
            if p.returncode or not os.path.isfile(tmp):
                raise Stop("FFmpeg could not convert %s:\n%s" % (n, err[-600:]))
            os.replace(tmp, mp4)
            done += sizes[n]
            self.progress(done / total)
        self.made.append("the movies as MP4 (Levels/Demos)")

    # -- French, German, Dutch and the sharper font, from the PS1 Europe disc
    def make_languages(self, game, work):
        self.part(40)
        langtool = self.tool("langtool.exe")
        packs_dir = os.path.join(game, "Languages")
        want_packs = self.languages
        have = all(os.path.isfile(os.path.join(packs_dir, d, "language.txt")) for _, d, _, _ in PACKS)
        if want_packs and have and (not self.font or os.path.isfile(os.path.join(game, "Font", "font.png"))):
            self.log("The French, German and Dutch packs are already there.")
            self.made.append("French, German and Dutch, with their voices (Languages)")
            if self.font:
                self.made.append("the sharper letters (Font)")
            return
        ps1 = os.path.join(work, "ps1-europe")
        self.step("Reading the PS1 Europe disc (its voices, a few minutes)")
        seen = [0]

        def line(s):
            if s.startswith(("ch0", "copied", "converted", "wrote")):
                seen[0] += 1
                self.progress(0.7 * min(1.0, seen[0] / 840.0))
        shutil.rmtree(ps1, ignore_errors=True)
        self.run_tool([langtool, "install", disc_bin(self.pal_path), ps1], line)
        voices = os.path.join(ps1, "Voices")
        for _, _, _, ren in PACKS:
            if ren and os.path.isdir(os.path.join(voices, ren[0])):
                shutil.rmtree(os.path.join(voices, ren[1]), ignore_errors=True)
                os.rename(os.path.join(voices, ren[0]), os.path.join(voices, ren[1]))
        self.step("Making the language packs")
        made_font = None
        for i, (n, folder, name, _) in enumerate(PACKS):
            self.check_cancel()
            dst = os.path.join(work, "pack-" + folder)
            shutil.rmtree(dst, ignore_errors=True)
            self.run_tool([langtool, "export", ps1, str(n), dst, folder, "voices"])
            # (the name as UTF-8: one typed on a command line can come out in another encoding)
            with open(os.path.join(dst, "language.txt"), "w", encoding="utf-8", newline="\n") as f:
                f.write("name = %s\n" % name)
            wheel = os.path.join(dst, "wheel.png")
            if os.path.isfile(wheel):        # (the PS1 wheel's 60-degree slice redrawn in the PC's 90-degree shape)
                os.replace(wheel, os.path.join(dst, "wheel-ps1.png"))
                wheel_picture(os.path.join(dst, "wheel-ps1.png"), wheel)
            fpng = os.path.join(dst, "font", "font.png")
            if os.path.isfile(fpng):
                if made_font is None:
                    made_font = os.path.join(work, "font-ps1.png")
                    shutil.copyfile(fpng, made_font)
                    shutil.copyfile(os.path.join(dst, "font", "characters.txt"), made_font + ".chars")
                if self.font:
                    font_hd(fpng, fpng)
            nvoices = len(os.listdir(os.path.join(dst, "voices"))) if os.path.isdir(os.path.join(dst, "voices")) else 0
            self.log("%s: %d voice files." % (name, nvoices))
            if want_packs:
                final = os.path.join(packs_dir, folder)
                shutil.rmtree(final, ignore_errors=True)
                os.makedirs(packs_dir, exist_ok=True)
                shutil.move(dst, final)
            self.progress(0.7 + 0.28 * (i + 1) / len(PACKS))
        if want_packs:
            self.made.append("French, German and Dutch, with their voices (Languages)")
        if self.font:
            if not made_font:
                self.notes.append("the PS1 disc's packs had no font: the sharper letters were not made.")
            else:
                fdir = os.path.join(game, "Font")
                os.makedirs(fdir, exist_ok=True)
                font_hd(made_font, os.path.join(fdir, "font.png"))
                shutil.copyfile(made_font + ".chars", os.path.join(fdir, "characters.txt"))
                self.log("The sharper letters: Font/font.png (1024 x 896).")
                self.made.append("the sharper letters (Font)")
        shutil.rmtree(ps1, ignore_errors=True)

    # -- the personal VPK
    def make_vpk(self, game):
        self.part(3)
        self.step("Making your own SheepD3D.vpk (trophy pictures, LiveArea)")
        if not os.path.isfile(self.vpk):
            raise Stop("The SheepD3D.vpk was not found: %s" % self.vpk)
        out = os.path.join(self.out, "SheepD3D.vpk")
        if os.path.abspath(self.vpk) == os.path.abspath(out):
            raise Stop("Choose the downloaded SheepD3D.vpk, not the one in the folder it makes.")
        entry = make_vpk_files(game, self.vpk, out)
        self.progress(1.0)
        self.log("SheepD3D.vpk made (%s and the LiveArea background replaced)." % entry)
        self.made.append("SheepD3D.vpk (beside this file): the game with trophy pictures from its bonus gallery and "
                         "its desert arch on the LiveArea")

    # -- the ACME training box, from the PS1 USA disc
    def make_acme(self, game, work):
        self.part(3)
        self.step("Making the ACME training box (PS1 USA hub)")
        img = cdimage.CdImage(self.usa_path)
        try:
            war_name = next((v[0] for k, v in img.files.items() if k.endswith("LEVELS/SCENE/SCENE.WAR")), None)
            dav_name = next((v[0] for k, v in img.files.items() if k.endswith("LEVELS/SCENE/SCENE.DAV")), None)
            if not war_name or not dav_name:
                raise Stop("The PS1 USA disc has no LEVELS/SCENE/SCENE.WAR and .DAV.")
            war = img.read(war_name)
            dav_tmp = os.path.join(work, "SCENE.DAV")
            img.copy(dav_name, dav_tmp)
        finally:
            img.close()
        mod = os.path.join(game, "Mods", "AcmeTraining")
        os.makedirs(os.path.join(mod, "models"), exist_ok=True)
        os.makedirs(os.path.join(mod, "levels"), exist_ok=True)
        with open(os.path.join(mod, "models", "ps1scene.WAR"), "wb") as f:
            f.write(acme_war(war))
        self.progress(0.3)
        self.run_tool([self.tool("psxdav_convert.exe"), dav_tmp, os.path.join(mod, "models", "ps1scene.DAV")])
        for rel, txt in (("mod.txt", ACME_MOD_TXT), (os.path.join("levels", "Scene.txt"), ACME_SCENE_TXT)):
            with open(os.path.join(mod, rel), "w", encoding="utf-8", newline="\n") as f:
                f.write(txt)
        self.progress(1.0)
        self.log("Mods/AcmeTraining made (on in the Start menu's MODS page; it shows in the hub).")
        self.made.append("the mod AcmeTraining: the PlayStation hub's ACME training box (Mods; Start > MODS)")


def livearea_bg(arch):
    """the desert arch (Decor.sdw picture 4) at 840 x 500 with the public LiveArea's title over its lower part
    (tools/vita_livearea.py: "Sheep, Dog 'n' Wolf" and "reVITAlized"), drawn 3 times larger and shrunk for smooth
    edges. The top middle, where the system's start gate sits, stays the picture's sky."""
    from PIL import Image, ImageDraw
    import vita_livearea as L
    k = L.S
    big = arch.convert("RGB").resize((840 * k, 500 * k), Image.LANCZOS, box=(30, 60, 482, 60 + 452 * 500 / 840))
    d = ImageDraw.Draw(big)
    L.text_shadowed(d, (440 * k, 400 * k), "Sheep, Dog 'n' Wolf", L.font(46 * k), (255, 255, 255), "mm")
    L.rev(d, 440 * k, 448 * k, 30 * k)
    return big.resize((840, 500), Image.LANCZOS)


def make_vpk_files(game, vpk_in, vpk_out):
    """a copy of the downloaded SheepD3D.vpk (a zip) with two entries rewritten: the trophy pack, with the bonus
    gallery's pictures (tools/sdw_trophies_art.py), and the LiveArea background, Decor.sdw picture 4 (the desert
    arch) with the title, 840 x 500, 8-bit indexed as the LiveArea needs. Every other entry is copied as it is."""
    import io
    from PIL import Image
    import sdw_trophies as T
    import sdw_trophies_art as A
    try:
        zin = zipfile.ZipFile(vpk_in)
    except (zipfile.BadZipFile, OSError):
        raise Stop("%s is not a .vpk (it should be the game's SheepD3D.vpk download)." % os.path.basename(vpk_in))
    with zin:
        names = zin.namelist()
        trp = [n for n in names if re.match(r"sce_sys/trophy/[^/]+_00/TROPHY\.TRP$", n, re.I)]
        if "eboot.bin" not in names or b"SDWR00001" not in zin.read("sce_sys/param.sfo") or not trp:
            raise Stop("%s is not the Sheep, Dog 'n' Wolf VPK (no SDWR00001 game with a trophy pack in it)."
                       % os.path.basename(vpk_in))
        cache = {}

        def pick(name, n, box):
            if name not in cache:
                cache[name] = A.gallery(game, name)
            return cache[name][n].crop(box)
        pics = [("ICON0.PNG", T.png(pick(*A.ICON).resize((320, 176), Image.LANCZOS)))]
        for i, ((g, _n, _d, _m), art) in enumerate(zip(T.TROPHIES, A.ART)):
            pics.append(("TROP%03d.PNG" % i, T.png(A.framed(pick(*art), g))))
        pack = T.build_trp([("TROPCONF.SFM", T.sfm(False)), ("TROP.SFM", T.sfm(True))] + pics)
        if not T.read_trp(pack)[3]:
            raise Stop("The trophy pack did not come out right (its checksum).")
        bg = livearea_bg(pick("Decor", 4, (0, 0, 512, 480)))
        bg = bg.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
        b = io.BytesIO()
        bg.save(b, "PNG", optimize=True)
        new = {trp[0]: pack, "sce_sys/livearea/contents/bg.png": b.getvalue()}
        with zipfile.ZipFile(vpk_out + ".part", "w") as zout:
            for info in zin.infolist():
                data = new.get(info.filename)
                zout.writestr(info, data if data is not None else zin.read(info.filename),
                              compress_type=info.compress_type)
    os.replace(vpk_out + ".part", vpk_out)
    return trp[0]


# ---- the window
# A sunny cartoon afternoon: a sky-blue sky with a big sun and fluffy clouds, orange desert mesas, a green meadow.
# Lilita One (SIL Open Font License, fonts/) for the headings, Segoe UI for the rest. All drawn with Python's own Tk:
# no pictures, nothing from the game.

INK, INK_SOFT = "#4a2330", "#7d5560"          # plum text
PLUM = "#7d3e4a"
SUN, SUN_H = "#f1be29", "#ffd95a"
ORANGE, ORANGE_H, ORANGE_D = "#e5812f", "#f29a4a", "#b75a22"
SAND, CREAM, FIELD = "#e8d88e", "#fff6dc", "#fffdf4"
GRASS, GRASS_D, GRASS_L = "#748c32", "#58702a", "#94ab45"
GOOD, BAD, WAIT = "#4f7d1c", "#c0392b", "#8a7a6a"


def _mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return "#%02x%02x%02x" % tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def _load_fonts():
    try:
        import ctypes
        p = os.path.join(FONTS, "LilitaOne-Regular.ttf")
        if os.path.isfile(p):
            ctypes.windll.gdi32.AddFontResourceExW(p, 0x10, 0)      # FR_PRIVATE: for this program only
    except Exception:
        pass


def window():
    import math
    import tkinter as tk
    import tkinter.font as tkfont
    from tkinter import filedialog, messagebox

    try:
        import ctypes
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except Exception:
        pass
    _load_fonts()
    root = tk.Tk()
    root.title("%s - installer %s" % (TITLE, VERSION))
    k = root.winfo_fpixels("1i") / 96.0

    def S(v):
        return int(round(v * k))
    W, H = 900, 676
    root.geometry("%dx%d" % (S(W), S(H)))
    root.resizable(False, False)
    fams = set(tkfont.families(root))
    head = "Lilita One" if "Lilita One" in fams else "Segoe UI Black"
    body = "Segoe UI"
    F_TITLE, F_SUB, F_HEAD = (head, 30), (body, 12, "italic"), (head, 14)
    F_BTN, F_BIG, F_BODY, F_SMALL, F_LOG = (head, 11), (head, 16), (body, 11), (body, 10), ("Consolas", 9)

    cv = tk.Canvas(root, width=S(W), height=S(H), highlightthickness=0, bd=0, bg="#9fdcf7")
    cv.pack()

    def rect(x0, y0, x1, y1, **kw):
        return cv.create_rectangle(S(x0), S(y0), S(x1), S(y1), **kw)

    def text(x, y, s, **kw):
        return cv.create_text(S(x), S(y), text=s, **kw)

    def rounded(x0, y0, x1, y1, r, **kw):
        x0, y0, x1, y1, r = S(x0), S(y0), S(x1), S(y1), S(r)
        pts = [x0 + r, y0, x1 - r, y0, x1, y0, x1, y0 + r, x1, y1 - r, x1, y1, x1 - r, y1, x0 + r, y1, x0, y1,
               x0, y1 - r, x0, y0 + r, x0, y0]
        return cv.create_polygon(pts, smooth=True, **kw)

    def oval(cx, cy, rx, ry, **kw):
        return cv.create_oval(S(cx - rx), S(cy - ry), S(cx + rx), S(cy + ry), **kw)

    # -- the sky: deep blue at the top to pale at the horizon
    top, low = (74, 164, 222), (196, 236, 250)
    for y in range(0, H, 2):
        rect(0, y, W, y + 2, fill=_mix(top, low, y / (H * 0.62)), width=0)
    # the sun, with soft rays
    sx, sy = 790, 62
    for i in range(16):
        a = i * math.pi / 8 + 0.1
        a0, a1 = a - 0.09, a + 0.09
        cv.create_polygon(S(sx + 46 * math.cos(a0)), S(sy + 46 * math.sin(a0)),
                          S(sx + 82 * math.cos(a)), S(sy + 82 * math.sin(a)),
                          S(sx + 46 * math.cos(a1)), S(sy + 46 * math.sin(a1)), fill="#ffe680", width=0)
    oval(sx, sy, 44, 44, fill="#ffe680", width=0)
    oval(sx, sy, 38, 38, fill=SUN, width=0)
    oval(sx - 10, sy - 12, 14, 10, fill=SUN_H, width=0)

    # fluffy clouds (they look a little like sheep)
    def cloud(cx, cy, s):
        for dx, dy, r in ((-1.6, 0.2, 0.75), (-0.8, -0.45, 0.95), (0.25, -0.65, 1.05), (1.25, -0.25, 0.85),
                          (1.9, 0.25, 0.6), (0, 0.25, 0.9)):
            oval(cx + dx * 22 * s + 2, cy + dy * 22 * s + 4, r * 22 * s, r * 20 * s, fill="#b9dff2", width=0)
        for dx, dy, r in ((-1.6, 0.2, 0.75), (-0.8, -0.45, 0.95), (0.25, -0.65, 1.05), (1.25, -0.25, 0.85),
                          (1.9, 0.25, 0.6), (0, 0.25, 0.9)):
            oval(cx + dx * 22 * s, cy + dy * 22 * s, r * 22 * s, r * 20 * s, fill="#ffffff", width=0)
    cloud(84, 58, 0.75)
    cloud(655, 30, 0.42)

    # desert mesas on the horizon, then the meadow
    hz = 616

    def mesa(x0, x1, h, col, shade):
        y = hz - h
        cv.create_polygon(S(x0), S(hz), S(x0 + 18), S(y + 10), S(x0 + 26), S(y), S(x1 - 26), S(y), S(x1 - 16), S(y + 14),
                          S(x1), S(hz), fill=col, width=0)
        cv.create_polygon(S(x1 - 26), S(y), S(x1 - 16), S(y + 14), S(x1), S(hz), S(x1 - 40), S(hz),
                          fill=shade, width=0)
        for j in range(1, 3):        # rock layers
            yy = y + h * j / 3.2
            cv.create_line(S(x0 + 12 + j * 3), S(yy), S(x1 - 14 - j * 3), S(yy), fill=shade, width=max(1, S(1.5)))
    mesa(-20, 210, 92, "#e0955f", "#c4703f")
    mesa(160, 330, 58, "#d98d5a", "#b86a3c")
    mesa(560, 760, 110, "#e0955f", "#c4703f")
    mesa(720, 930, 70, "#d47b49", "#a85a35")
    pts = [S(0), S(H)]
    for x in range(0, W + 20, 20):
        pts += [S(x), S(hz + 6 + 5 * math.sin(x * 0.03) + 3 * math.sin(x * 0.11))]
    pts += [S(W), S(H)]
    cv.create_polygon(pts, fill=GRASS, width=0)
    rect(0, hz + 30, W, H, fill=GRASS_D, width=0)
    for i in range(70):              # grass tufts
        x = (i * 137) % W + 6 * math.sin(i)
        y = hz + 14 + (i * 53) % 50
        if y > H - 30:
            continue
        cv.create_line(S(x), S(y), S(x - 4), S(y - 9), fill=GRASS_L, width=max(1, S(2)))
        cv.create_line(S(x), S(y), S(x + 1), S(y - 11), fill=GRASS_L, width=max(1, S(2)))
        cv.create_line(S(x), S(y), S(x + 5), S(y - 8), fill=GRASS_L, width=max(1, S(2)))

    # -- the title
    t = "Sheep, Dog 'n' Wolf"
    for dx, dy in ((3, 3), (2, 2)):
        text(W / 2 - 60 + dx, 40 + dy, t, font=F_TITLE, fill=PLUM)
    text(W / 2 - 60, 40, t, font=F_TITLE, fill=SUN_H)
    text(W / 2 - 60, 76, "for the PS Vita  \u2022  makes the Vita's game folder from your own copy of the game",
         font=F_SUB, fill="#20435c")

    def panel(x0, y0, x1, y1, title):
        rounded(x0 + 4, y0 + 5, x1 + 4, y1 + 5, 14, fill="#2f6f93", width=0, stipple="gray50")
        rounded(x0, y0, x1, y1, 14, fill=CREAM, outline=PLUM, width=max(1, S(2)))
        if title:
            rounded(x0 + 16, y0 - 12, x0 + 30 + tkfont.Font(root, font=F_HEAD).measure(title) / k, y0 + 13, 10,
                    fill=ORANGE, outline=PLUM, width=max(1, S(2)))
            text(x0 + 23, y0, title, font=F_HEAD, fill="#ffffff", anchor="w")

    class Button:
        def __init__(self, x0, y0, x1, y1, label, command, primary=False, font=None):
            self.command, self.enabled, self.primary, self.hover = command, True, primary, False
            self.shadow = rounded(x0, y0 + 3, x1, y1 + 3, 9, width=0)
            self.shape = rounded(x0, y0, x1, y1, 9, width=max(1, S(2)))
            self.label = text((x0 + x1) / 2, (y0 + y1) / 2, label, font=font or F_BTN)
            for item in (self.shape, self.label):
                cv.tag_bind(item, "<Enter>", lambda e: self.set_hover(True))
                cv.tag_bind(item, "<Leave>", lambda e: self.set_hover(False))
                cv.tag_bind(item, "<Button-1>", lambda e: self.enabled and self.command())
            self.paint()

        def set_hover(self, h):
            self.hover = h
            cv.configure(cursor="hand2" if h and self.enabled else "")
            self.paint()

        def set_enabled(self, on):
            self.enabled = on
            self.paint()

        def paint(self):
            if self.primary:
                fill = (ORANGE_H if self.hover else ORANGE) if self.enabled else "#d9c9b0"
                fg, sh = ("#ffffff" if self.enabled else "#9a8c7c"), (ORANGE_D if self.enabled else "#bfae96")
            else:
                fill = ("#fff0b8" if self.hover else SAND) if self.enabled else "#eee6cf"
                fg, sh = (INK if self.enabled else "#b0a294"), ("#b89f55" if self.enabled else "#d8ccb0")
            cv.itemconfigure(self.shape, fill=fill, outline=PLUM if self.enabled else "#c9b8a8")
            cv.itemconfigure(self.shadow, fill=sh)
            cv.itemconfigure(self.label, fill=fg)

    # -- what you have
    pc, pal, usa, vpk = tk.StringVar(), tk.StringVar(), tk.StringVar(), tk.StringVar()
    desk = os.path.join(os.path.expanduser("~"), "Desktop")
    out = tk.StringVar(value=os.path.join(desk if os.path.isdir(desk) else os.path.expanduser("~"),
                                          "Sheep Dog n Wolf for Vita"))
    movies, langs, font, acme = (tk.BooleanVar(value=True) for _ in range(4))
    running = {"inst": None}
    field_font = tkfont.Font(root, font=F_SMALL)
    fields = {}
    panel(36, 108, 864, 340, "Your game")

    def field_row(y, label, sub, hint, var, buttons):
        text(58, y - 7, label, font=(body, 11, "bold"), fill=INK, anchor="w")
        text(58, y + 10, sub, font=(body, 9), fill=INK_SOFT, anchor="w")
        x1 = 860 - 22 - 96 * len(buttons)
        rounded(240, y - 16, x1, y + 16, 8, fill=FIELD, outline="#c7a882", width=max(1, S(1.5)))
        shown = text(254, y, "", font=F_SMALL, anchor="w")
        dot = cv.create_oval(0, 0, 0, 0, width=0, state="hidden")
        badge = text(x1 - 12, y, "", font=(body, 9, "bold"), anchor="e")
        fields[str(var)] = (shown, hint, dot, badge, y, x1)
        cv.tag_bind(shown, "<Button-1>", lambda e: buttons[0][1]())
        bx = x1 + 10
        for lbl, cmd in buttons:
            Button(bx, y - 16, bx + 86, y + 16, lbl, cmd)
            bx += 96
        var.trace_add("write", lambda *a: show_field(var))
        show_field(var)

    def show_field(var):
        shown, hint, dot, badge, y, x1 = fields[str(var)]
        bw = (cv.bbox(badge)[2] - cv.bbox(badge)[0] + S(26)) if cv.itemcget(badge, "text") else 0
        room = S(x1 - 254 - 12) - bw
        s = var.get()
        if not s:
            cv.itemconfigure(shown, text=hint, fill="#a8917e", font=(body, 10, "italic"))
            return
        s = os.path.normpath(s)
        while field_font.measure(s) > room and len(s) > 8:
            s = "\u2026" + s[2:]
        cv.itemconfigure(shown, text=s, fill=INK, font=F_SMALL)

    def set_badge(var, ok, msg):
        shown, hint, dot, badge, y, x1 = fields[str(var)]
        if ok is None:
            cv.itemconfigure(badge, text="")
            cv.itemconfigure(dot, state="hidden")
        else:
            col = {True: GOOD, False: BAD, "wait": WAIT}[ok]
            cv.itemconfigure(badge, text=msg, fill=col)
            bx = cv.bbox(badge)
            cv.coords(dot, bx[0] - S(13), S(y - 4.5), bx[0] - S(4), S(y + 4.5))
            cv.itemconfigure(dot, fill=col, state="normal")
        show_field(var)
        paint_checks()

    status_of = {}

    def check(var, kind):
        path = var.get()
        status_of[str(var)] = None
        if not path:
            set_badge(var, None, "")
            return
        set_badge(var, "wait", "checking\u2026")

        def work():
            try:
                if kind == "pc":
                    res = check_pc(path)
                else:
                    boot = ps1_boot(path).upper()
                    want = PS1_PAL_BOOT if kind == "pal" else PS1_USA_BOOT
                    if boot == want:
                        res = (True, "Europe disc" if kind == "pal" else "USA disc")
                    elif boot in (PS1_PAL_BOOT, PS1_USA_BOOT):
                        res = (False, "that is the %s disc" % ("Europe" if boot == PS1_PAL_BOOT else "USA"))
                    else:
                        res = (False, "not this game's PS1 disc")
            except Exception:
                res = (False, "cannot be read")
            if var.get() == path:
                def show():
                    status_of[str(var)] = res[0]
                    set_badge(var, *res)
                root.after(0, show)
        threading.Thread(target=work, daemon=True).start()

    IMAGES = [("Disc images", "*.cue *.bin *.iso *.img"), ("All files", "*.*")]

    def pick_file(var, title, kind):
        p = filedialog.askopenfilename(title=title, filetypes=IMAGES)
        if p:
            var.set(p)
            check(var, kind)

    def pick_vpk():
        p = filedialog.askopenfilename(title="The SheepD3D.vpk you downloaded", filetypes=[("Vita games", "*.vpk"),
                                                                                         ("All files", "*.*")])
        if not p:
            return
        vpk.set(p)
        try:
            with zipfile.ZipFile(p) as z:
                ok = b"SDWR00001" in z.read("sce_sys/param.sfo")
        except Exception:
            ok = False
        status_of[str(vpk)] = ok
        set_badge(vpk, ok, "the game's VPK" if ok else "not this game's VPK")

    def pick_dir(var, title, kind=None):
        p = filedialog.askdirectory(title=title)
        if p:
            var.set(p)
            if kind:
                check(var, kind)

    field_row(146, "PC game", "needed", "the PC CD's image (.cue/.bin/.iso), or a folder with the game", pc,
              [("Image\u2026", lambda: pick_file(pc, "Your PC CD image", "pc")),
               ("Folder\u2026", lambda: pick_dir(pc, "The folder with the game (or the CD drive)", "pc"))])
    field_row(188, "PlayStation, Europe", "optional", "Sheep, Dog 'n' Wolf (Europe): French, German, Dutch voices",
              pal, [("Image\u2026", lambda: pick_file(pal, "Your PS1 Europe disc image", "pal"))])
    field_row(230, "PlayStation, USA", "optional", "Sheep Raider (USA): the ACME training box", usa,
              [("Image\u2026", lambda: pick_file(usa, "Your PS1 USA disc image", "usa"))])
    field_row(272, "Downloaded VPK", "optional", "SheepD3D.vpk: adds trophy pictures and a LiveArea from your game", vpk,
              [("File\u2026", lambda: pick_vpk())])
    field_row(314, "Folder to make", "on this PC", "", out,
              [("Change\u2026", lambda: pick_dir(out, "Where to make the folder for the Vita"))])

    # -- what to make
    panel(36, 362, 864, 468, "What to make")
    checks = []

    def check_row(x, y, var, label, note, needs=None):
        box = rounded(x, y - 9, x + 18, y + 9, 5, width=max(1, S(1.5)))
        mark = cv.create_line(S(x + 4), S(y), S(x + 8), S(y + 5), S(x + 15), S(y - 5), fill="#ffffff",
                              width=S(2.6), capstyle="round", joinstyle="round")
        t1 = text(x + 28, y - 1, label, font=(body, 11, "bold"), anchor="w")
        t2 = text(x + 28, y + 16, note, font=(body, 9), anchor="w")
        checks.append((var, box, mark, t1, t2, needs))

        def toggle(e):
            if running["inst"] is None and (needs is None or needs.get()):
                var.set(not var.get())
        for item in (box, mark, t1, t2):
            cv.tag_bind(item, "<Button-1>", toggle)
            cv.tag_bind(item, "<Enter>", lambda e: cv.configure(cursor="hand2"))
            cv.tag_bind(item, "<Leave>", lambda e: cv.configure(cursor=""))
        var.trace_add("write", lambda *a: paint_checks())

    def paint_checks():
        for var, box, mark, t1, t2, needs in checks:
            avail = needs is None or bool(needs.get())
            on = var.get() and avail
            cv.itemconfigure(box, fill=ORANGE if on else FIELD, outline=PLUM if avail else "#cdbba6")
            cv.itemconfigure(mark, state="normal" if on else "hidden")
            cv.itemconfigure(t1, fill=INK if avail else "#b8a796")
            cv.itemconfigure(t2, fill=INK_SOFT if avail else "#c9b9a8")

    check_row(60, 392, movies, "The movies", "the intro and the credits as MP4 (FFmpeg, downloaded if needed)")
    check_row(480, 392, langs, "French, German, Dutch", "texts with their own voices (PlayStation Europe disc)", pal)
    check_row(60, 438, font, "Sharper letters", "the PlayStation font, drawn 4x finer (PlayStation Europe disc)", pal)
    check_row(480, 438, acme, "ACME training box", "a mod: the PS1 hub's tutorial box (PlayStation USA disc)", usa)
    pal.trace_add("write", lambda *a: paint_checks())
    usa.trace_add("write", lambda *a: paint_checks())
    paint_checks()

    # -- progress and the log
    status = text(40, 488, "Choose your PC game, then press Make.", font=(body, 11, "bold"), fill="#173a52",
                  anchor="w")
    percent = text(862, 488, "", font=(head, 12), fill="#173a52", anchor="e")
    rounded(36, 500, 864, 518, 9, fill=FIELD, outline=PLUM, width=max(1, S(1.5)))
    fill_bar = rounded(38, 502, 38, 516, 7, fill=SUN, width=0, state="hidden")
    panel(36, 528, 864, 588, None)
    logbox = tk.Text(root, wrap="word", state="disabled", bg=CREAM, fg=INK_SOFT, font=F_LOG, relief="flat", bd=0,
                     highlightthickness=0, selectbackground=SAND, padx=S(4), pady=S(2))
    cv.create_window(S(48), S(534), anchor="nw", window=logbox, width=S(804), height=S(48))
    logbox.tag_configure("step", foreground=ORANGE_D, font=(body, 9, "bold"))
    logbox.tag_configure("bad", foreground=BAD)
    text(40, 655, "Your game files stay on this PC. The folder it makes is yours: do not share it.",
         font=(body, 9, "italic"), fill="#eef6d8", anchor="w")

    def ui(fn):
        root.after(0, fn)

    def log(s, tag=None):
        def add():
            logbox.configure(state="normal")
            logbox.insert("end", s + "\n", tag or ())
            logbox.see("end")
            logbox.configure(state="disabled")
        ui(add)

    def step(s):
        log(s, "step")
        ui(lambda: cv.itemconfigure(status, text=s + "\u2026", fill="#173a52"))

    def setbar(f):
        f = max(0.0, min(1.0, f))

        def paint():
            if f <= 0:
                cv.itemconfigure(fill_bar, state="hidden")
                cv.itemconfigure(percent, text="")
                return
            x1 = 38 + max(14, 824 * f)
            x0, y0, y1, r = S(38), S(502), S(516), S(7)
            x1 = S(x1)
            cv.coords(fill_bar, x0 + r, y0, x1 - r, y0, x1, y0, x1, y0 + r, x1, y1 - r, x1, y1, x1 - r, y1, x0 + r, y1,
                      x0, y1, x0, y1 - r, x0, y0 + r, x0, y0)
            cv.itemconfigure(fill_bar, state="normal")
            cv.itemconfigure(percent, text="%d%%" % round(f * 100))
        ui(paint)

    def finish(ok, msg, folder=None):
        running["inst"] = None
        go.set_enabled(True)
        stop.set_enabled(False)
        cv.itemconfigure(status, text=msg.split("\n")[0], fill=GOOD if ok else BAD)
        if ok:
            if messagebox.askyesno(TITLE, msg + "\n\nOpen the folder now?"):
                os.startfile(folder)
        else:
            messagebox.showerror(TITLE, msg)

    def start():
        if not pc.get() or not os.path.exists(pc.get()):
            messagebox.showerror(TITLE, "Choose your PC game first: the PC CD's image, the CD drive or the game's folder.")
            return
        for var, what in ((pal, "PlayStation Europe"), (usa, "PlayStation USA")):
            if var.get() and not os.path.exists(var.get()):
                messagebox.showerror(TITLE, "The %s disc image was not found." % what)
                return
        if vpk.get() and not os.path.isfile(vpk.get()):
            messagebox.showerror(TITLE, "The SheepD3D.vpk was not found.")
            return
        for var in (pc, pal, usa, vpk):
            if var.get() and status_of.get(str(var)) is False:
                if not messagebox.askyesno(TITLE, "%s did not pass the check (see the red note beside it). Try anyway?"
                                           % os.path.basename(var.get())):
                    return
        try:
            os.makedirs(out.get(), exist_ok=True)
        except OSError as e:
            messagebox.showerror(TITLE, "The folder cannot be made there: %s" % e)
            return
        inst = Installer(pc.get(), out.get(), pal=pal.get() or None, usa=usa.get() or None, movies=movies.get(),
                         languages=langs.get(), font=font.get(), acme=acme.get(), log=log, step=step, bar=setbar,
                         vpk=vpk.get() or None)
        running["inst"] = inst
        go.set_enabled(False)
        stop.set_enabled(True)
        setbar(0)

        def work():
            try:
                inst.run()
                ui(lambda: finish(True, "Done! Your folder is ready:\n%s\n\nCopy the \"sheepdogwolf\" folder in it "
                                  "to ux0:data on the Vita (see the READ ME there)." % inst.out, inst.out))
            except Stop as e:
                msg = str(e)
                log(msg, "bad")
                ui(lambda: finish(False, msg))
            except Exception:
                log(traceback.format_exc(), "bad")
                ui(lambda: finish(False, "Something went wrong; the details are in the box below the bar."))
        threading.Thread(target=work, daemon=True).start()

    def cancel():
        if running.get("inst"):
            running["inst"].cancelled = True
            cv.itemconfigure(status, text="Stopping\u2026", fill=WAIT)

    stop = Button(606, 604, 716, 638, "Stop", cancel)
    go = Button(728, 600, 864, 642, "Make", start, primary=True, font=F_BIG)
    stop.set_enabled(False)
    if os.environ.get("SDW_INSTALLER_SHOT"):      # (a picture of the window for checking its look, then close)
        for var, val in ((pc, os.environ.get("SDW_SHOT_PC")), (pal, os.environ.get("SDW_SHOT_PAL"))):
            if val:
                var.set(val)
                check(var, "pc" if var is pc else "pal")

        def shot():
            try:
                from PIL import ImageGrab
                root.update()
                x, y = cv.winfo_rootx(), cv.winfo_rooty()
                ImageGrab.grab((x, y, x + cv.winfo_width(), y + cv.winfo_height())).save(os.environ["SDW_INSTALLER_SHOT"])
            finally:
                root.destroy()
        root.after(3000, shot)
    root.mainloop()


def main():
    args = sys.argv[1:]
    if not args:
        window()
        return

    def val(flag):
        return args[args.index(flag) + 1] if flag in args else None
    if not val("--pc") or not val("--out"):
        print(__doc__)
        sys.exit(2)
    inst = Installer(val("--pc"), val("--out"), pal=val("--pal"), usa=val("--usa"),
                     movies="--no-movies" not in args, languages="--no-languages" not in args,
                     font="--no-font" not in args, acme="--no-acme" not in args, ffmpeg=val("--ffmpeg"),
                     tools=val("--tools"), bar=lambda f: None, vpk=val("--vpk"))
    try:
        inst.run()
    except Stop as e:
        print("STOPPED: %s" % e)
        sys.exit(1)


if __name__ == "__main__":
    main()
