"""Reads CD images (ISO 9660 with Joliet long names) straight from the file: .iso (2048-byte sectors), .bin
(2352-byte raw sectors, Mode 1 or Mode 2 form 1, as the PC and PlayStation discs are dumped) or a .cue naming a .bin.
Python's own library only.

    img = CdImage(path)
    img.files            {"LEVELS/DEMOS/INTRO0.BVS": ("Levels/Demos/intro0.BVS", lba, size), ...}  (key: upper case)
    img.read(name)       the whole file
    img.copy(name, dst)  written to dst, in pieces
"""
import os
import re
import struct

SECTOR = 2048
SYNC = b"\x00" + b"\xff" * 10 + b"\x00"


class NotAnImage(Exception):
    pass


def bin_of_cue(path):
    """the data track's file named by a .cue (its first FILE line), beside it"""
    with open(path, "r", errors="replace") as f:
        for line in f:
            m = re.match(r'\s*FILE\s+"?([^"]+?)"?\s+BINARY', line, re.I)
            if m:
                p = os.path.join(os.path.dirname(path), m.group(1))
                if os.path.isfile(p):
                    return p
                raise NotAnImage("%s names %s, which is not beside it." % (os.path.basename(path), m.group(1)))
    raise NotAnImage("%s names no disc image file." % os.path.basename(path))


class CdImage:
    def __init__(self, path):
        if path.lower().endswith(".cue"):
            path = bin_of_cue(path)
        self.path = path
        self.f = open(path, "rb")
        head = self.f.read(16)
        if head[:12] == SYNC:
            self.raw = 2352
            self.skip = 16 if head[15] == 1 else 24       # Mode 1: data after the 16-byte header; Mode 2 form 1: 24
        else:
            self.raw, self.skip = SECTOR, 0
        self.files = {}
        pvd = self.sector(16)
        if pvd[1:6] != b"CD001":
            raise NotAnImage("%s is not a CD image (no ISO 9660 file system)." % os.path.basename(path))
        root, joliet = pvd[156:190], False
        for n in range(17, 32):                           # a Joliet volume descriptor: the long (Unicode) names
            d = self.sector(n)
            if d[1:6] != b"CD001" or d[0] == 255:
                break
            if d[0] == 2 and d[88:91] in (b"%/@", b"%/C", b"%/E"):
                root, joliet = d[156:190], True
                break
        self.joliet = joliet
        self.volume = pvd[40:72].decode("ascii", "replace").strip()
        self._walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "", 0)

    def close(self):
        self.f.close()

    def sector(self, lba, count=1):
        out = bytearray()
        for i in range(count):
            self.f.seek((lba + i) * self.raw + self.skip)
            out += self.f.read(SECTOR)
        return bytes(out)

    def _walk(self, lba, size, prefix, depth):
        if depth > 16:
            return
        data = self.sector(lba, (size + SECTOR - 1) // SECTOR)
        pos = 0
        while pos < len(data):
            n = data[pos]
            if n == 0:                                    # (records never cross a sector: on to the next one)
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            rec = data[pos:pos + n]
            pos += n
            if len(rec) < 34:
                break
            nl = rec[32]
            raw_name = rec[33:33 + nl]
            if raw_name in (b"\x00", b"\x01"):
                continue
            name = raw_name.decode("utf-16-be", "replace") if self.joliet else raw_name.decode("latin-1")
            name = name.split(";")[0]
            if not self.joliet and name.endswith("."):
                name = name[:-1]
            flb, fsize, flags = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0], rec[25]
            full = prefix + name
            if flags & 2:
                self._walk(flb, fsize, full + "/", depth + 1)
            else:
                self.files[full.upper()] = (full, flb, fsize)

    def has(self, name):
        return name.upper() in self.files

    def name(self, name):
        return self.files[name.upper()][0]

    def size(self, name):
        return self.files[name.upper()][2]

    def listdir(self, folder):
        """every file under a folder (its names as on the disc), any depth"""
        pre = folder.upper().rstrip("/") + "/"
        return sorted(v[0] for k, v in self.files.items() if k.startswith(pre))

    def chunks(self, name, piece=256):
        _, lba, size = self.files[name.upper()]
        left, n = size, 0
        if self.raw == SECTOR:                            # (plain 2048-byte sectors: one read per piece)
            self.f.seek(lba * SECTOR)
            while left > 0:
                b = self.f.read(min(left, piece * SECTOR))
                if not b:
                    raise IOError("the image ends inside %s" % name)
                left -= len(b)
                yield b
            return
        while left > 0:
            count = min(piece, (left + SECTOR - 1) // SECTOR)
            self.f.seek((lba + n) * self.raw)
            blob = self.f.read(count * self.raw)
            if len(blob) < count * self.raw:
                raise IOError("the image ends inside %s" % name)
            out = b"".join(blob[i * self.raw + self.skip:i * self.raw + self.skip + SECTOR] for i in range(count))
            out = out[:left]
            left -= len(out)
            n += count
            yield out

    def read(self, name):
        return b"".join(self.chunks(name))

    def copy(self, name, dst):
        with open(dst + ".part", "wb") as o:
            for b in self.chunks(name):
                o.write(b)
        os.replace(dst + ".part", dst)
