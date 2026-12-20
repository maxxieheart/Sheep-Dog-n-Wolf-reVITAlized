"""Where a PS Vita crash happened: reads a psp2core-*.psp2dmp (the system's crash report, from ux0:data/) and prints
each thread's program counter and link register as functions and source lines of the game.

    python vita/tools/crash_where.py <psp2core-....psp2dmp> [build-vita/SheepD3D]

The game is loaded at a different address on the console than in the ELF (the main thread's entry point gives the
difference). Needs VitaSDK's arm-vita-eabi-addr2line ($VITASDK/bin, or C:/vitasdk/bin)."""
import gzip
import os
import struct
import subprocess
import sys

dump_path = sys.argv[1]
elf_path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "..", "build-vita", "SheepD3D")
sdk = os.environ.get("VITASDK", "C:/vitasdk")
addr2line = os.path.join(sdk, "bin", "arm-vita-eabi-addr2line")
readelf = os.path.join(sdk, "bin", "arm-vita-eabi-readelf")

d = open(dump_path, "rb").read()
if d[:2] == b"\x1f\x8b":
    d = gzip.decompress(d)

# the notes of the ELF core file, by name
notes = {}
phoff, = struct.unpack_from("<I", d, 0x1c)
phentsize, phnum = struct.unpack_from("<HH", d, 0x2a)
for i in range(phnum):
    p_type, p_off, _, _, p_filesz = struct.unpack_from("<5I", d, phoff + i * phentsize)
    if p_type == 4:
        namesz, descsz, _ = struct.unpack_from("<III", d, p_off)
        name = d[p_off + 12:p_off + 12 + namesz].rstrip(b"\0").decode()
        notes[name] = p_off + 12 + ((namesz + 3) & ~3)


def records(note):
    base = notes[note]
    count = struct.unpack_from("<I", d, base + 4)[0]
    o = base + 8
    for _ in range(count):
        size = struct.unpack_from("<I", d, o)[0]
        yield struct.unpack_from("<%dI" % (size // 4), d, o), d[o:o + size]
        o += size


threads = {}
for w, raw in records("THREAD_INFO"):
    name = raw[8:40].split(b"\0")[0].decode(errors="replace")
    threads[w[1]] = {"name": name, "entry": w[13], "stop": w[29], "fault_addr": w[37]}

elf_entry = int([l for l in subprocess.run([readelf, "-h", elf_path], capture_output=True, text=True).stdout.splitlines()
                 if "Entry point" in l][0].split()[-1], 16)
main = next(iter(threads.values()))
shift = main["entry"] - elf_entry
print("the game is loaded 0x%x higher on the console than in %s" % (shift, elf_path))


def where(addr):
    a = (addr & ~1) - shift
    out = subprocess.run([addr2line, "-f", "-C", "-i", "-e", elf_path, "0x%x" % a], capture_output=True, text=True).stdout
    lines = out.strip().splitlines()
    return "0x%08x -> %s" % (a, " / ".join(l[:120] for l in lines[::2])) if lines else "0x%08x" % a


# the memory saved in the report (thread stacks among it), to walk each stack for return addresses into the game
memory = []
for i in range(phnum):
    p_type, p_off, p_vaddr, _, p_filesz = struct.unpack_from("<5I", d, phoff + i * phentsize)
    if p_type == 1 and p_filesz:
        memory.append((p_vaddr, p_vaddr + p_filesz, p_off))

text_end = elf_entry + 0x400000  # the game's code is the first few MB above its entry
text_lo, text_hi = elf_entry - 0x2000 + shift, text_end + shift


def stack_trail(sp, depth):
    for lo, hi, off in memory:
        if lo <= sp < hi:
            found = []
            for a in range(sp & ~3, min(hi, sp + 0x4000), 4):
                v = struct.unpack_from("<I", d, off + a - lo)[0]
                if v & 1 and text_lo <= v < text_hi:  # a Thumb return address in the game
                    found.append(where(v - 2))  # the call before it
                    if len(found) >= depth:
                        break
            return found
    return []


seen = set()
for w, _ in records("THREAD_REG_INFO"):
    t = threads.get(w[1], {"name": "?", "stop": 0, "fault_addr": 0})
    pc, lr, sp = w[17], w[16], w[15]
    flag = "  <== STOPPED (reason 0x%x, address 0x%x)" % (t["stop"], t["fault_addr"]) if t["stop"] else ""
    trail = stack_trail(sp, 12)
    key = (t["name"], tuple(trail))
    if key in seen:
        print("\n%s (same as above)" % t["name"])
        continue
    seen.add(key)
    print("\n%s%s" % (t["name"], flag))
    print("  pc " + where(pc))
    print("  lr " + where(lr))
    for line in trail:
        print("  .. " + line)
