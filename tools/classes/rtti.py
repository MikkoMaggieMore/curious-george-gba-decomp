# Recover the game's hand-rolled RTTI: per-class type IDs and the virtual
# GetTypeId / GetClassName / Cast methods, then name every vtable and build
# the inheritance tree from the Cast chain.
import struct, json, sys
rom = open(sys.argv[1], 'rb').read()
H = lambda o: struct.unpack_from('<H', rom, o)[0]
W = lambda o: struct.unpack_from('<I', rom, o)[0]
A = lambda o: 0x08000000 + o
def cstr(a):
    o = a - 0x08000000; return rom[o:rom.index(b'\0', o)].decode('latin1')
def lit(o):  # Thumb "ldr rX, [pc, #imm]" at o -> literal value
    h = H(o); return W(((o + 4) & ~3) + (h & 0xff) * 4)
def bl(o):   # Thumb BL pair at o -> target
    hi, lo = H(o), H(o + 2)
    if (hi & 0xf800) != 0xf000 or (lo & 0xf800) != 0xf800: return None
    off = ((hi & 0x7ff) << 12) | ((lo & 0x7ff) << 1)
    if off & 0x400000: off -= 0x800000
    return A(o) + 4 + off
# 1. type IDs: a string in .rodata immediately followed by a pointer to itself
ids = {}
for o in list(range(0x6a000, 0x70000, 4)) + list(range(0x3d0000, 0x3dc820, 4)):
    w = W(o)
    if (0x0806a000 <= w or 0x083d0000 <= w) and w < A(o) and A(o) - w <= 64:
        try: s = cstr(w)
        except Exception: continue
        if s.isprintable() and len(s) >= 3 and ((w - 0x08000000 + len(s) + 1 + 3) & ~3) == o:
            ids[A(o)] = s
# 2. scan code for the three method shapes
gettype, getname, cast = {}, {}, {}
for o in range(0, 0x70000, 2):
    h = H(o)
    if (h & 0xf800) == 0x4800 and (h >> 8 & 7) == 0:       # ldr r0, [pc, #x]
        v = lit(o)
        if v in ids:
            if H(o + 2) == 0x4770: gettype[A(o)] = v
            elif H(o + 2) == 0x6800 and H(o + 4) == 0x4770: getname[A(o)] = v
    if h == 0xb500 and H(o + 2) == 0x1c02 and (H(o + 4) & 0xff00) == 0x4800 and H(o + 6) == 0x4281:
        v = lit(o + 4)
        if v in ids:
            base = None
            for k in range(8, 24, 2):          # BL Base::Cast in the mismatch path
                t = bl(o + k)
                if t: base = t; break
            cast[A(o)] = (v, base)
    # root shape (Entity::Cast): push {lr}; mov r3,r0; ldr r0,=id; mov r2,#0; cmp r1,r0; ... (no base call)
    if h == 0xb500 and H(o + 2) == 0x1c03 and (H(o + 4) & 0xff00) == 0x4800 and H(o + 6) == 0x2200 and H(o + 8) == 0x4281:
        v = lit(o + 4)
        if v in ids: cast[A(o)] = (v, None)
print(len(ids), 'type IDs;', len(gettype), 'GetTypeId,', len(getname), 'GetClassName,', len(cast), 'Cast')
# 3. inheritance from Cast chain
cast_by_id = {v: a for a, (v, b) in cast.items()}
parent = {}
for a, (v, b) in cast.items():
    if b in cast: parent[ids[v]] = ids[cast[b][0]]
    else: parent[ids[v]] = None if b is None else 'external@%x' % b
roots = [c for c in parent if parent[c] is None or str(parent[c]).startswith('external')]
print('roots:', [(r, parent[r]) for r in roots])
json.dump({'ids': {hex(k): v for k, v in ids.items()},
           'gettype': {hex(k): ids[v] for k, v in gettype.items()},
           'getname': {hex(k): ids[v] for k, v in getname.items()},
           'cast': {hex(k): [ids[v], hex(b) if b else None] for k, (v, b) in cast.items()},
           'parent': parent}, open(sys.argv[2], 'w'), indent=1)
missing = sorted(set(ids.values()) - set(parent))
print('IDs with no Cast found:', missing)
