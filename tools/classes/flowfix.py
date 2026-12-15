# Compute flow repairs for old-GCC Thumb code:
#  * far branches: BL used as a long jump inside the same routine
#  * switch tables: "lsl r0,#2; ldr rX,=ptr; add r0,rX; ldr r0,[r0]; mov pc,r0"
import struct, sys, json, bisect
rom = open(sys.argv[1], 'rb').read()
H = lambda o: struct.unpack_from('<H', rom, o)[0]
W = lambda o: struct.unpack_from('<I', rom, o)[0]
END = 0x70000
bl = []
for o in range(0, END - 2, 2):
    hi, lo = H(o), H(o + 2)
    if (hi & 0xf800) == 0xf000 and (lo & 0xf800) == 0xf800:
        off = ((hi & 0x7ff) << 12) | ((lo & 0x7ff) << 1)
        if off & 0x400000: off -= 0x800000
        t = o + 4 + off
        if 0 <= t < END: bl.append((o, t))
# data references to code (vtables, tables, literal pools): any word == 0x08xxxxxx|1
dref = set()
for o in range(0, len(rom) - 3, 4):
    w = W(o)
    if 0x08000000 <= w < 0x08000000 + END and w & 1: dref.add(w - 0x08000001)
for o in range(0x3dc874, 0x3dc874 + 0x6124, 4):
    w = W(o)
    if 0x08000000 <= w < 0x08000000 + END and w & 1: dref.add(w - 0x08000001)
is_push = lambda t: (H(t) & 0xff00) in (0xb500, 0xb400)
bl_targets = {}
for o, t in bl: bl_targets.setdefault(t, []).append(o)
# routine entries: data-referenced code, or BL targets that begin with a prologue
entries = sorted({t for t in dref} | {t for t in bl_targets if is_push(t)})
def routine(a):
    i = bisect.bisect_right(entries, a) - 1
    return entries[i] if i >= 0 else None
far = []
for o, t in bl:
    if t in entries: continue
    ro, rt = routine(o), routine(t)
    if ro is not None and ro == rt: far.append((o, t))
# also: BL into the middle of another routine where the target is not an entry and the
# BL's own routine is huge -- leave those alone (report only)
odd = [(o, t) for o, t in bl if t not in entries and routine(o) != routine(t)]
# switch tables
tables = []
for o in range(0, END, 2):
    h = H(o)
    if (h & 0xff87) != 0x4687: continue
    rx = (h >> 3) & 7
    # walk back for: ldr rX,[rX]; add rX,rX,rY ; ldr rY,[pc,#imm]; lsl rX,rX,#2 ; cmp rX,#N
    base = None; n = None
    for k in range(o - 2, o - 24, -2):
        hk = H(k)
        if (hk & 0xf800) == 0x4800 and base is None:
            lit = ((k + 4) & ~3) + (hk & 0xff) * 4
            p = W(lit)
            if 0x08000000 <= p < 0x08000000 + END: base = p - 0x08000000
        if (hk & 0xf800) == 0x2800 and n is None:   # cmp rN,#imm
            n = (hk & 0xff) + 1
    if base is None: continue
    if n is None:
        n = 0
        while n < 256:
            v = W(base + 4 * n)
            if not (0x08000000 <= v < 0x08000000 + END): break
            n += 1
    targets = [W(base + 4 * i) for i in range(n)]
    if all(0x08000000 <= v < 0x08000000 + END for v in targets) and targets:
        tables.append({'site': 0x08000000 + o, 'table': 0x08000000 + base, 'targets': [v & ~1 for v in targets]})
json.dump({'far_branches': [[0x08000000 + o, 0x08000000 + t] for o, t in far],
           'switch_tables': tables, 'entries': [0x08000000 + e for e in entries]}, open(sys.argv[2], 'w'))
print(len(entries), 'routine entries;', len(far), 'far-branch BLs;', len(odd), 'cross-routine non-entry BLs (left as calls);',
      len(tables), 'switch tables with', sum(len(t['targets']) for t in tables), 'cases')
big = {}
for o, t in far: big[routine(o)] = big.get(routine(o), 0) + 1
print('routines with most far branches:', [(hex(0x08000000 + k), v) for k, v in sorted(big.items(), key=lambda x: -x[1])[:8]])
