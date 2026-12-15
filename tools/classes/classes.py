import struct, json, re, glob, bisect
rom = open('romwork/cg.gba','rb').read()
R = lambda a: struct.unpack_from('<I', rom, a - 0x08000000)[0]
def cstr(a):
    o = a - 0x08000000; return rom[o:rom.index(b'\0', o)].decode('latin1')
isstr = lambda w: 0x0806a000 <= w < 0x0806e000
# --- decompiled bodies and call graph
bodies, name2addr, addr2name = {}, {}, {}
for f in sorted(glob.glob('out2/src/*.c')):
    txt = open(f).read()
    for m in re.finditer(r'^// (\S+) @ 0x([0-9a-f]+) .*?\n(.*?)(?=^// \S+ @ 0x|\Z)', txt, re.S | re.M):
        n, a, b = m.group(1), int(m.group(2), 16), m.group(3)
        bodies[a] = b; name2addr[n] = a; addr2name[a] = n
def callees(a):
    out = []
    for c in re.findall(r'\b([A-Za-z_][A-Za-z0-9_]*)\s*\(', bodies.get(a, '')):
        if c in name2addr and name2addr[c] != a and name2addr[c] not in out: out.append(name2addr[c])
    return out
refs = {int(k, 16): v for k, v in json.load(open('refs.json')).items()}
vts = {t['addr']: t for t in json.load(open('vt.json'))}
own_vts = lambda a: sorted(set(refs.get(a, {}).get('vt', [])))
NEW = name2addr['operator_new']
# --- factory table
fac = []
a = 0x0806a818
while a < 0x0806abb0:
    w = R(a)
    if isstr(w) and cstr(w).isprintable() and len(cstr(w)) > 2:
        fac.append({'name': cstr(w), 'entry': a, 'fn1': R(a+4), 'fn2': R(a+8), 'create': R(a+12)}); a += 16
    else: a += 4
print(len(fac), 'factory entries; first:', fac[0]['name'], hex(fac[0]['entry']))
# --- resolve create -> ctor -> vtables
def resolve(create):
    c = create & ~1
    body = bodies.get(c, '')
    m = re.search(r'operator_new\((0x[0-9a-f]+|\d+)\)', body)
    size = int(m.group(1), 0) if m else None
    cs = [x for x in callees(c) if x != NEW]
    ctor = None
    for x in cs:
        if own_vts(x): ctor = x; break
    if ctor is None and own_vts(c): ctor = c
    return size, ctor
classes = []
for e in fac:
    size, ctor = resolve(e['create'])
    v = own_vts(ctor) if ctor else []
    base = None
    if ctor:
        for x in callees(ctor):
            if own_vts(x) and x != ctor: base = x; break
    classes.append(dict(e, size=size, ctor=ctor, vtables=v, base_ctor=base, base_vtables=own_vts(base) if base else []))
json.dump(classes, open('classes.json', 'w'), indent=1)
ok = sum(1 for c in classes if c['vtables'])
print('resolved vtables for', ok, 'of', len(classes))
for c in classes:
    print('%-22s size=%-6s ctor=%-10s vt=%s base=%s' % (c['name'], hex(c['size']) if c['size'] else '?', hex(c['ctor']) if c['ctor'] else '-', [hex(x) for x in c['vtables']], [hex(x) for x in c['base_vtables']]))
