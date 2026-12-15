# Name vtables: primary vtables by the RTTI methods they contain, secondary
# ones by the constructor that installs them. Also builds the C++ base chain
# from constructors (a constructor calls its base constructor first).
import struct, json, re, glob, sys
rom = open('romwork/cg.gba', 'rb').read()
rtti = json.load(open('rtti.json'))
DATA_SRC, DATA_LEN = 0x3dc874, 0x6124
def ram_word(a): return struct.unpack_from('<I', rom, DATA_SRC + a - 0x02000000)[0]
def ram_h(a): return struct.unpack_from('<h', rom, DATA_SRC + a - 0x02000000)[0]
code = lambda p: 0x08000000 <= p < 0x08070000 or 0x03001fa4 <= p < 0x03002ea0
def read_vtable(a):
    ents = []; o = a + 8
    while o + 8 <= 0x02000000 + DATA_LEN:
        f = ram_word(o + 4)
        if not code(f) or ram_h(o + 2) != 0: break
        ents.append({'delta': ram_h(o), 'fn': f}); o += 8
    return ents
rtti_m = {}
for kind in ('gettype', 'getname', 'cast'):
    for a, v in rtti[kind].items():
        rtti_m[int(a, 16)] = (kind, v if isinstance(v, str) else v[0])
# constructors / destructors from the decompilation
bodies = {}; names = {}
for f in glob.glob(sys.argv[1] + '/*.c'):
    t = open(f).read()
    for m in re.finditer(r'^// (\S+) @ 0x([0-9a-f]+) .*?\n(.*?)(?=^// \S+ @ 0x|\Z)', t, re.S | re.M):
        a = int(m.group(2), 16); bodies[a] = m.group(3); names[m.group(1)] = a
store = re.compile(r'\*\(undefined \*\*\)\((param_1|this) \+ (0x[0-9a-f]+|\d+)\) = &DAT_(020[0-9a-f]{5});|\*\(undefined \*\*\)(param_1|this) = &DAT_(020[0-9a-f]{5});')
ctors = {}
for a, b in bodies.items():
    st = []
    for m in store.finditer(b):
        if m.group(3): st.append((int(m.group(2), 0), int(m.group(3), 16)))
        else: st.append((0, int(m.group(5), 16)))
    if not st: continue
    is_dtor = bool(re.search(r'param_2 & 1\) != 0', b))
    first_call = None
    for c in re.findall(r'\b(FUN_[0-9a-f]{8}|[A-Za-z_]\w*)\s*\(', b):
        if c in names and names[c] != a: first_call = names[c]; break
    ctors[a] = {'stores': st, 'dtor': is_dtor, 'first_call': first_call}
# all vtables = scanned ones + everything a ctor/dtor installs
vt_addrs = {t['addr'] for t in json.load(open('vt.json'))}
for c in ctors.values(): vt_addrs |= {v for _, v in c['stores']}
vtables = {}
for a in sorted(vt_addrs):
    ents = read_vtable(a)
    cls = None
    for i, e in enumerate(ents):
        if (e['fn'] & ~1) in rtti_m and e['delta'] == 0: cls = rtti_m[e['fn'] & ~1][1]; break
    vtables[a] = {'entries': ents, 'rtti_class': cls}
# class of each constructor = the RTTI class of the primary vtable it installs
def ctor_class(c):
    for off, v in sorted(c['stores']):
        if vtables[v]['rtti_class']: return vtables[v]['rtti_class']
    return None
for a, c in ctors.items():
    c['class'] = ctor_class(c)
    # secondary vtables: installed by a class ctor but carry no RTTI of their own
    if c['class'] and not c['dtor']:
        for off, v in c['stores']:
            vt = vtables[v]
            if not vt['rtti_class']: vt.setdefault('installed_by', set()).add((c['class'], off))
for vt in vtables.values():
    if 'installed_by' in vt: vt['installed_by'] = sorted(vt['installed_by'])
# C++ base from constructor chain
cxx_base = {}
for a, c in ctors.items():
    if c['class'] and not c['dtor'] and c['first_call'] in ctors:
        b = ctors[c['first_call']].get('class') or ctor_class(ctors[c['first_call']])
        if b and b != c['class']: cxx_base.setdefault(c['class'], set()).add(b)
named = sum(1 for v in vtables.values() if v['rtti_class'])
sec = sum(1 for v in vtables.values() if not v['rtti_class'] and v.get('installed_by'))
print('vtables:', len(vtables), ' primary named by RTTI:', named, ' secondary named via ctor:', sec,
      ' unnamed:', len(vtables) - named - sec)
print('ctors/dtors parsed:', len(ctors), ' with class:', sum(1 for c in ctors.values() if c['class']))
mism = {k: sorted(v) for k, v in cxx_base.items() if rtti['parent'].get(k) not in v}
print('RTTI parent vs ctor base mismatches:', {k: (rtti['parent'].get(k), v) for k, v in mism.items()})
json.dump({'vtables': {hex(k): v for k, v in vtables.items()},
           'ctors': {hex(k): v for k, v in ctors.items()},
           'cxx_base': {k: sorted(v) for k, v in cxx_base.items()}}, open('vtnames.json', 'w'), indent=1, default=list)
