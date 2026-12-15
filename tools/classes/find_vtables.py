# Find g++ 2.95 vtables in the EWRAM .data image (ROM 0x083dc874 -> 0x02000000).
# Entry = {s16 delta; s16 index; u32 fn}. fn is a Thumb/ARM code address or 0.
import struct, sys, json
rom = open(sys.argv[1], 'rb').read()
SRC, BASE, LEN = 0x3dc874, 0x02000000, 0x6124
data = rom[SRC:SRC+LEN]
def code(p): return 0x08000000 <= p < 0x08070000 or 0x03001fa4 <= p < 0x03002ea0
def ent(off):
    d, i, f = struct.unpack_from('<hhI', data, off); return d, i, f
tables = []
off = 0
while off + 16 <= LEN:
    d0, i0, f0 = ent(off)
    # g++ 2.95 vtable: header entry {0,0,typeinfo-or-0}, then method entries with fn in code
    n = 0; o = off + 8
    while o + 8 <= LEN:
        d, i, f = ent(o)
        if code(f) and -0x400 < d <= 0 and i == 0: n += 1; o += 8
        else: break
    if d0 == 0 and i0 == 0 and (f0 == 0 or code(f0)) and n >= 1:
        tables.append({'addr': BASE+off, 'n': n, 'fns': [ent(off+8+8*k)[2] for k in range(n)], 'deltas':[ent(off+8+8*k)[0] for k in range(n)]})
        off = o
    else:
        off += 4
json.dump(tables, open(sys.argv[2], 'w'), indent=0)
print(len(tables), 'candidate vtables;', sum(t['n'] for t in tables), 'entries')
from collections import Counter
print('sizes', sorted(Counter(t['n'] for t in tables).items()))
for t in tables[:12]: print(hex(t['addr']), t['n'], [hex(f) for f in t['fns'][:6]], t['deltas'][:6])
