"""Blanks the builder's own folders out of the tools put in the installer: a compiler keeps source file names (SDL's
__FILE__ in its error messages) as full paths, e.g. C:\\Users\\<name>\\...\\build\\_deps\\sdl3-src\\src\\gpu\\SDL_gpu.c.
Each such path up to its source tree (the "...-src" or "src" folder) becomes dots of the same length, so nothing else in
the program moves. Then the file is checked: the user's name must be nowhere in it.

    python scrub_paths.py <user name> <file.exe> ...      exit 1 if a name is left"""
import re
import sys

name = sys.argv[1].encode()
bad = 0
for path in sys.argv[2:]:
    data = open(path, "rb").read()
    pat = re.compile(rb"[A-Za-z]:[\\/][^\x00\r\n\"<>|]*?(?=[\\/][^\\/\x00]*-src[\\/]|[\\/]src[\\/])")
    count = [0]

    def blank(m):
        if name.lower() not in m.group(0).lower():
            return m.group(0)
        count[0] += 1
        return b"." * len(m.group(0))
    out = pat.sub(blank, data)
    # (UTF-16 copies of the same, should there be any)
    wide = re.compile(re.escape(name.decode()).encode("utf-16-le"), re.I)
    if wide.search(out):
        out = wide.sub(b"_\x00" * len(name), out)
        count[0] += 1
    assert len(out) == len(data)
    if out != data:
        open(path, "wb").write(out)
    left = len(re.findall(re.escape(name), out, re.I))
    print("%s: %d path(s) blanked, %d left" % (path, count[0], left))
    bad += left
sys.exit(1 if bad else 0)
