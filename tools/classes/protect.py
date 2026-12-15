# Entries the data cleanup must keep: BL targets from the code region, and addresses
# stored in .data (vtables, copied to EWRAM) or in the code/.rodata area below 0x08080000.
import struct, sys
rom = open(sys.argv[1], 'rb').read()
H = lambda o: struct.unpack_from('<H', rom, o)[0]; W = lambda o: struct.unpack_from('<I', rom, o)[0]
END = 0x6a068; keep = set()
for o in range(0, END - 2, 2):
    hi, lo = H(o), H(o + 2)
    if (hi & 0xf800) == 0xf000 and (lo & 0xf800) == 0xf800:
        off = ((hi & 0x7ff) << 12) | ((lo & 0x7ff) << 1)
        if off & 0x400000: off -= 0x800000
        keep.add(0x08000000 + o + 4 + off)
for lo_, hi_ in ((0, 0x80000), (0x3dc874, 0x3dc874 + 0x6124)):
    for o in range(lo_, hi_, 4):
        w = W(o)
        if 0x08000000 <= w < 0x08000000 + END: keep.add(w & ~1)
open(sys.argv[2], 'w').write('\n'.join('0x%08x' % a for a in sorted(keep)) + '\n')
print(len(keep), 'protected addresses')
