# Combine RTTI, factory table, constructors and vtables into one class table.
import struct, json, re
rom = open('romwork/cg.gba', 'rb').read()
H = lambda a: struct.unpack_from('<H', rom, a - 0x08000000)[0]
rtti = json.load(open('rtti.json')); vn = json.load(open('vtnames.json'))
fac = json.load(open('classes.json')); blocks = {b['class']: b for b in json.load(open('blocks.json'))}
VT = {int(k, 16): v for k, v in vn['vtables'].items()}
CT = {int(k, 16): v for k, v in vn['ctors'].items()}
def bl_targets(a, limit=96):
    out = []; a &= ~1
    for o in range(a, a + limit, 2):
        hi, lo = H(o), H(o + 2)
        if (hi & 0xf800) == 0xf000 and (lo & 0xf800) == 0xf800:
            off = ((hi & 0x7ff) << 12) | ((lo & 0x7ff) << 1)
            if off & 0x400000: off -= 0x800000
            out.append(o + 4 + off)
        if (hi == 0x4770 or (hi & 0xff00) == 0xbd00 or (hi & 0xff00) == 0xbc00) and out: break
    return out
def movsize(a):  # r0 argument of the first BL (the allocator): movs/lsls or ldr =imm
    a &= ~1
    W = lambda x: struct.unpack_from('<I', rom, x - 0x08000000)[0]
    for o in range(a, a + 64, 2):
        h = H(o)
        if (h & 0xf800) == 0xf000: return None
        if (h & 0xff00) == 0x4800:
            v = W(((o + 4) & ~3) + (h & 0xff) * 4)
            return v if v < 0x10000 else None
        if (h & 0xff00) == 0x2000:
            v = h & 0xff; n = H(o + 2)
            if (n & 0xf800) == 0x0000 and (n & 7) == 0 and ((n >> 3) & 7) == 0: v <<= (n >> 6) & 31
            return v
    return None
norm = lambda s: re.sub(r'^(SideScrolling|Placed|UI)', '', s.replace('_', ''))
rtti_names = set(rtti['ids'].values())
def primary(ctor):
    c = CT.get(ctor)
    if not c: return None, []
    st = sorted(c['stores']); prim = None
    for off, v in st:
        if VT[v]['rtti_class']: prim = (off, v); break
    return prim, [(off, v) for off, v in st if not prim or v != prim[1]]
tu = {}
for a, v in rtti['cast'].items(): tu.setdefault(v[0], [None, None])[0] = int(a, 16)
for kind in ('gettype', 'getname'):
    for a, v in rtti[kind].items():
        r = tu.setdefault(v, [None, None]); r[1] = max(r[1] or 0, int(a, 16) + 8)
def in_tu(cls, a):
    r = tu.get(cls); return bool(r and r[0] and r[1] and r[0] <= a <= r[1])
classes = {}
def add(name, **kw):
    c = classes.setdefault(name, {'name': name}); c.update({k: v for k, v in kw.items() if v is not None})
    return c
# 1. factory classes
claimed = {}
for e in fac:
    if not (0x08000000 <= e['create'] < 0x08070000):
        add(e['name'], factory_name=e['name'], factory_entry=hex(e['entry']), note='factory entry has no create function'); continue
    tg = bl_targets(e['create'])
    ctor = tg[1] if len(tg) >= 2 else None
    size = movsize(e['create'])
    if ctor not in CT: ctor = None
    prim, sec = primary(ctor) if ctor else (None, [])
    rc = VT[prim[1]]['rtti_class'] if prim else None
    name = rc if rc and (norm(rc) == norm(e['name']) or in_tu(rc, ctor)) else e['name']
    c = add(name, factory_name=e['name'], factory_entry=hex(e['entry']), create=hex(e['create'] & ~1),
            ctor=hex(ctor) if ctor else None, size=hex(size) if size else None,
            primary_vtable=hex(prim[1]) if prim else None, vptr_offset=hex(prim[0]) if prim else None,
            secondary_vtables=[[hex(o), hex(v)] for o, v in sec] if prim else None)
    if prim: claimed[prim[1]] = name
    if rc and name != rc: c['rtti_class_inherited'] = rc
# fix factory classes whose RTTI ctor is the class's own (merge short names)
# 2. RTTI classes without a factory entry: primary vtable = unclaimed vtable with that RTTI, installed by a ctor
for a, c in CT.items():
    if c['dtor']: continue
    prim, sec = primary(a)
    if not prim or prim[1] in claimed: continue
    rc = VT[prim[1]]['rtti_class']
    if not in_tu(rc, a): continue
    if rc in classes and classes[rc].get('primary_vtable'): continue
    # a ctor whose own class is rc: it must not merely be a base ctor of something else (base ctors install rc's own vtable)
    add(rc, ctor=hex(a), primary_vtable=hex(prim[1]), vptr_offset=hex(prim[0]),
        secondary_vtables=[[hex(o), hex(v)] for o, v in sec]); claimed[prim[1]] = rc
# 3. RTTI facts + destructors
for k, v in rtti['ids'].items(): add(v, type_id=k, rtti_parent=rtti['parent'].get(v))
for kind in ('gettype', 'getname', 'cast'):
    for a, v in rtti[kind].items():
        add(v if isinstance(v, str) else v[0], **{kind: a})
vt2class = {int(c['primary_vtable'], 16): n for n, c in classes.items() if c.get('primary_vtable')}
for a, c in CT.items():
    if not c['dtor']: continue
    for off, v in c['stores']:
        if v in vt2class: classes[vt2class[v]].setdefault('dtors', []).append(hex(a)); break
# 4. C++ base from ctor chain
ctor2class = {int(c['ctor'], 16): n for n, c in classes.items() if c.get('ctor')}
for n, c in classes.items():
    if not c.get('ctor'): continue
    fc = CT[int(c['ctor'], 16)]['first_call']
    if fc in ctor2class: c['cxx_base'] = ctor2class[fc]
    elif fc in CT:
        p, _ = primary(fc)
        if p: c['cxx_base'] = vt2class.get(p[1], VT[p[1]]['rtti_class'])
# 5. states from rodata blocks
for n, b in blocks.items():
    if n in classes and b['states']: classes[n]['state_names'] = [s['name'] for s in b['states']]
json.dump(classes, open('final_classes.json', 'w'), indent=1)
print(len(classes), 'classes;', sum(1 for c in classes.values() if c.get('primary_vtable')), 'with primary vtable;',
      sum(1 for c in classes.values() if c.get('cxx_base')), 'with C++ base;', sum(1 for c in classes.values() if c.get('size')), 'with size')
for n in sorted(classes):
    c = classes[n]
    print('%-32s vt=%-10s base=%-24s rtti_parent=%-22s size=%-6s sec=%d' % (n, c.get('primary_vtable', '-'), c.get('cxx_base', '-'), c.get('rtti_parent', '-'), c.get('size', '-'), len(c.get('secondary_vtables', []))))

# ---- second pass: engine bases, inlined-base detection, aliases -------------
ENGINE = {0x2005afc: ('EngineObject', 'registers itself with the singleton at 0x03002120 (0x08052fd4); ID field at +8'),
          0x2005a94: ('EngineListObject', 'links itself into the global object list at [0x020003c8]+0xa04')}
for v, (n, why) in ENGINE.items():
    add(n, primary_vtable=hex(v), vptr_offset='0x4', inferred_name=True, note=why)
classes['EngineListObject'].update(ctor='0x80529dc', dtors=['0x8052a50'], cxx_base='EngineObject')
classes['EngineObject'].update(dtors=['0x8069f1c'])
classes['Entity']['cxx_base'] = 'EngineListObject'
vt2class = {int(c['primary_vtable'], 16): n for n, c in classes.items() if c.get('primary_vtable')}
for n, c in classes.items():
    if not c.get('ctor') or n in ('EngineListObject',): continue
    st = CT[int(c['ctor'], 16)]['stores']
    own = int(c['primary_vtable'], 16) if c.get('primary_vtable') else None
    seq = [v for off, v in st if hex(off) == c.get('vptr_offset')]
    if own in seq:
        i = seq.index(own)
        if i > 0 and seq[i - 1] in vt2class: c['cxx_base'] = vt2class[seq[i - 1]]
    if not c.get('cxx_base') or c['cxx_base'] == n:
        fc = CT[int(c['ctor'], 16)]['first_call']
        if fc == 0x80529dc: c['cxx_base'] = 'EngineListObject'
# aliases: two factory names creating the same class
byvt = {}
for n in sorted(classes):
    v = classes[n].get('primary_vtable')
    if v: byvt.setdefault(v, []).append(n)
for v, ns in byvt.items():
    if len(ns) > 1:
        keep = ns[0]
        for other in ns[1:]:
            classes[keep].setdefault('aliases', []).append(classes[other].get('factory_name', other))
            classes[keep].setdefault('factory_entries', [classes[keep].get('factory_entry')]).append(classes[other].get('factory_entry'))
            del classes[other]
json.dump(classes, open('final_classes.json', 'w'), indent=1)
print('after pass 2:', len(classes), 'classes;', sum(1 for c in classes.values() if c.get('cxx_base')), 'with C++ base')

# ---- third pass: base = first callee that is a known class constructor ------
import glob
bodies = {}; fname = {}
for f in glob.glob('out2/src/*.c'):
    t = open(f).read()
    for m in re.finditer(r'^// (\S+) @ 0x([0-9a-f]+) .*?\n(.*?)(?=^// \S+ @ 0x|\Z)', t, re.S | re.M):
        bodies[int(m.group(2), 16)] = m.group(3); fname[m.group(1)] = int(m.group(2), 16)
ctor2class = {int(c['ctor'], 16): n for n, c in classes.items() if c.get('ctor')}
for n, c in classes.items():
    if c.get('cxx_base') or not c.get('ctor'): continue
    for callee in re.findall(r'\b(FUN_[0-9a-f]{8}|[A-Za-z_]\w*)\s*\(', bodies.get(int(c['ctor'], 16), '')):
        a = fname.get(callee)
        if a in ctor2class and ctor2class[a] != n: c['cxx_base'] = ctor2class[a]; break
json.dump(classes, open('final_classes.json', 'w'), indent=1)
print('after pass 3:', sum(1 for c in classes.values() if c.get('cxx_base')), 'with C++ base;', 'missing:', [n for n, c in classes.items() if c.get('primary_vtable') and not c.get('cxx_base')])

# ---- fourth pass: inlined Entity ctor whose vptr store was optimised away ----
# Entity's ctor (0x08053714) = EngineListObject ctor, then +0x1c/+0x20/+0x24 = args,
# +0x26 = 0xffff, +0x28 = 0. A class ctor that calls the EngineListObject ctor itself
# and then performs those writes has Entity inlined into it.
ent = re.compile(r'\(param_1 \+ 0x26\) = 0xffff')
for n, c in classes.items():
    if c.get('cxx_base') == 'EngineListObject' and n != 'Entity' and c.get('ctor') and ent.search(bodies.get(int(c['ctor'], 16), '')):
        c['cxx_base'] = 'Entity'; c['entity_ctor_inlined'] = True
json.dump(classes, open('final_classes.json', 'w'), indent=1)
