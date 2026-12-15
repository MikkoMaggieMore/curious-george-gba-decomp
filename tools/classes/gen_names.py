# Produce Ghidra names (names.tsv) and per-class virtual slot / state tables (class_layout.json).
import json
C = json.load(open('final_classes.json')); VN = json.load(open('vtnames.json'))
R = json.load(open('rtti.json')); BL = json.load(open('blocks.json'))
VT = VN['vtables']
PURE, TERM = 0x08067b34, 0x0806922c
SPECIAL = {2: 'dtor', 13: 'GetClassName', 14: 'Cast'}
rows = []   # kind, addr, namespace, name, comment
def fn(addr, ns, name, cmt=''): rows.append(('func', addr, ns, name, cmt))
def lab(addr, ns, name, cmt=''): rows.append(('label', addr, ns, name, cmt))
fn(PURE | 1, '', '__pure_virtual', 'g++ 2.95 libgcc: called if a pure virtual is invoked')
fn(TERM | 1, '', '__terminate', 'calls the handler pointer at 0x03002550')
# parents before children
order, seen = [], set()
def visit(n):
    if n in seen or n not in C: return
    if C[n].get('cxx_base'): visit(C[n]['cxx_base'])
    seen.add(n); order.append(n)
for n in sorted(C): visit(n)
named_fn = {}
layout = {}
for n in order:
    c = C[n]; L = layout[n] = {'slots': [], 'states': []}
    if c.get('primary_vtable'):
        v = int(c['primary_vtable'], 16)
        lab(v, n, 'vtable', 'primary vtable (g++ 2.95: {s16 delta, s16 index, fn} entries after an 8-byte header); vptr at +%s' % c.get('vptr_offset'))
        ents = VT[c['primary_vtable']]['entries']
        base = C.get(c.get('cxx_base') or '', {})
        bents = VT[base['primary_vtable']]['entries'] if base.get('primary_vtable') else []
        for i, e in enumerate(ents):
            f = e['fn'] & ~1
            inherited = i < len(bents) and (bents[i]['fn'] & ~1) == f
            if inherited: kind = 'inherited'
            elif f == PURE: kind = 'pure'
            elif i >= len(bents): kind = 'new'
            else: kind = 'override'
            L['slots'].append({'slot': i, 'fn': hex(e['fn']), 'kind': kind})
            if kind in ('new', 'override') and f not in named_fn:
                s = SPECIAL.get(i)
                name = ('~' + n) if s == 'dtor' else s if s else 'vf%02X' % i
                fn(e['fn'], n, name, 'virtual slot %d of %s (%s)' % (i, n, kind)); named_fn[f] = (n, name)
    if c.get('ctor') and int(c['ctor'], 16) not in named_fn:
        fn(int(c['ctor'], 16) | 1, n, n, 'constructor'); named_fn[int(c['ctor'], 16)] = (n, n)
    for d in c.get('dtors') or []:
        if int(d, 16) not in named_fn: fn(int(d, 16) | 1, n, '~' + n, 'destructor (deleting when flags & 1)'); named_fn[int(d, 16)] = (n, '~' + n)
    if c.get('create'): fn(int(c['create'], 16) | 1, n, 'Create', 'factory create function, table entry %s ("%s")' % (c.get('factory_entry'), c.get('factory_name')))
    if c.get('type_id'): lab(int(c['type_id'], 16), n, 'kTypeName', 'type ID: its address identifies the class; holds a pointer to the name string')
    if c.get('gettype'): fn(int(c['gettype'], 16) | 1, n, 'TypeId', 'static: returns &%s::kTypeName' % n)
    if c.get('getname'): fn(int(c['getname'], 16) | 1, n, 'GetClassName', 'virtual slot 13')
    if c.get('cast'): fn(int(c['cast'], 16) | 1, n, 'Cast', 'virtual slot 14: returns this if id matches, else base Cast')
# secondary vtables: per class, the LAST vtable stored at each non-primary offset is the
# class's own vtable for that base subobject; derived classes store inherited ones again,
# so the owner is the shallowest class that installs it. Earlier stores at the same offset
# come from inlined constructors of the (unnamed) secondary base classes.
CTS = VN['ctors']
depth = {n: order.index(n) for n in order}
def anc(n):
    out = []
    while C.get(n, {}).get('cxx_base'): n = C[n]['cxx_base']; out.append(n)
    return out
owner2 = {}; transient = set()
for n in order:
    c = C[n]
    if not c.get('ctor'): continue
    st = CTS[c['ctor']]['stores']
    last = {}
    for off, v in st: last.setdefault(off, []).append(v)
    for off, vs in last.items():
        if hex(off) == c.get('vptr_offset'): continue
        transient.update(vs[:-1])
        v = vs[-1]
        if v not in owner2 or owner2[v][0] in [n] + [] and False: pass
        if v not in owner2: owner2[v] = (n, off)
        else:
            o = owner2[v][0]
            if o not in anc(n) and n in anc(o): owner2[v] = (n, off)
sec_of = {}
for v, (n, off) in owner2.items():
    lab(v, n, 'vtable_at_0x%x' % off, 'secondary vtable (multiple inheritance) for the base subobject at this+0x%x; inherited unchanged by subclasses that do not override it' % off)
    sec_of.setdefault(n, []).append((off, v))
for v in sorted(transient - set(owner2)):
    lab(v, '', 'secondary_base_vtable_%07x' % v, 'vtable of an unnamed secondary base class (stored by its inlined constructor, then replaced)')
# states: assign by the class whose source-file range (Cast .. TypeId/GetClassName) holds the handlers
tu = {}
for n, c in C.items():
    if c.get('cast') and c.get('gettype'):
        tu[n] = (int(c['cast'], 16), max(int(c['gettype'], 16), int(c.get('getname', '0x0'), 16)) + 8)
def owner(a):
    for n, (lo, hi) in tu.items():
        if lo <= a <= hi: return n
unowned = []
for b in BL:
    for s in b['states']:
        h = [x & ~1 for x in s['handlers']]
        votes = [owner(x) for x in h]
        o = max(set(votes), key=votes.count) if any(votes) else None
        if o is None:
            unowned.append(s['name'])
            for role, a in zip(('Enter', 'Exit', 'Update'), h):
                if a not in named_fn:
                    fn(a | 1, '', '%s_%s_%07x' % (s['name'], role, a), 'state handler; owning class has no RTTI (not yet named)'); named_fn[a] = ('', role)
            layout.setdefault('(unnamed owner)', {'slots': [], 'states': []})['states'].append({'state': s['name'], 'enter': hex(h[0]), 'exit': hex(h[1]), 'update': hex(h[2])})
            continue
        rec = {'state': s['name'], 'enter': hex(h[0]), 'exit': hex(h[1]), 'update': hex(h[2])}
        if rec not in layout.setdefault(o, {'slots': [], 'states': []})['states']:
            layout[o]['states'].append(rec)
        for role, a in zip(('Enter', 'Exit', 'Update'), h):
            if a not in named_fn:
                fn(a | 1, o, '%s_%s' % (s['name'], role), 'state handler (pointer-to-member in the state table)'); named_fn[a] = (o, role)
for n, lst in sec_of.items():
    layout.setdefault(n, {'slots': [], 'states': []})['secondary_vtables'] = [['0x%x' % o, '0x%08x' % v] for o, v in sorted(lst)]
json.dump(layout, open('class_layout.json', 'w'), indent=1)
with open('names.tsv', 'w') as f:
    for k, a, ns, nm, cm in rows: f.write('%s\t0x%08x\t%s\t%s\t%s\n' % (k, a, ns, nm, cm))
print(len(rows), 'names;', sum(1 for r in rows if r[0] == 'func'), 'functions,', sum(1 for r in rows if r[0] == 'label'), 'labels;',
      sum(len(l['states']) for l in layout.values()), 'states assigned;', len(unowned), 'states unowned:', sorted(set(unowned))[:12])
