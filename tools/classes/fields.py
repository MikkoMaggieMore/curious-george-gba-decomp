# Recover per-class field layouts from how class methods access `this` (param_1)
# in the decompiled output. Writes fields.json:
#   {class: {"size": n, "fields": [[offset, size, kind, name], ...], "methods": [addr, ...]}}
import json, re, glob, sys
from collections import Counter, defaultdict
C = json.load(open(sys.argv[1]))
src = sys.argv[2]
SIZE = {'undefined1': 1, 'byte': 1, 'char': 1, 'bool': 1, 'uchar': 1, 'undefined': 1,
        'undefined2': 2, 'short': 2, 'ushort': 2, 'word': 2,
        'undefined4': 4, 'int': 4, 'uint': 4, 'dword': 4, 'float': 4, 'code': 4,
        'undefined8': 8, 'longlong': 8, 'ulonglong': 8}
KIND = {'char': 's8', 'short': 's16', 'int': 's32', 'byte': 'u8', 'uchar': 'u8', 'bool': 'bool',
        'ushort': 'u16', 'uint': 'u32', 'undefined1': 'u8', 'undefined2': 'u16', 'undefined4': 'u32',
        'undefined': 'u8', 'word': 'u16', 'dword': 'u32', 'undefined8': 'u64'}
acc = re.compile(r'\*\((?P<t>[A-Za-z_]\w*) (?P<stars>\*+)\)\(param_1 \+ (?P<off>0x[0-9a-f]+|\d+)\)')
acc0 = re.compile(r'\*\((?P<t>[A-Za-z_]\w*) (?P<stars>\*+)\)param_1\b')
use = defaultdict(Counter)   # class -> (off, size, kind) -> count
methods = defaultdict(list)
for f in glob.glob(src + '/*.c'):
    t = open(f).read()
    for m in re.finditer(r'^// (\S+) @ 0x([0-9a-f]+) .*?\n(.*?)(?=^// \S+ @ 0x|\Z)', t, re.S | re.M):
        name, body = m.group(1), m.group(3)
        if '::' not in name: continue
        cls, meth = name.split('::', 1)
        if cls not in C or meth in ('Create', 'TypeId'): continue
        if 'param_1' not in body.split('{', 1)[0]: continue
        methods[cls].append(int(m.group(2), 16))
        for a in list(acc.finditer(body)) + list(acc0.finditer(body)):
            off = int(a.group('off'), 0) if 'off' in a.groupdict() and a.group('off') else 0
            ty, stars = a.group('t'), a.group('stars')
            if len(stars) >= 2: size, kind = 4, 'ptr'      # *(T **)(this+o): field is a pointer
            else:
                size = SIZE.get(ty, 4); kind = KIND.get(ty, 'u32')
                if ty == 'code': kind = 'fnptr'
            if off < 0x1000: use[cls][(off, size, kind)] += 1
def ancestors(n):
    out = []
    while C.get(n, {}).get('cxx_base'): n = C[n]['cxx_base']; out.append(n)
    return out
out = {}
for n, c in C.items():
    if not c.get('primary_vtable'): continue
    cnt = Counter()
    for k in [n] + ancestors(n): cnt.update(use.get(k, {}))
    # vtable pointers
    fixed = {int(c.get('vptr_offset', '0x4'), 16): (4, 'vptr', 'vtable')}
    for k in [n] + ancestors(n):
        for off, v in (C[k].get('secondary_vtables') or []):
            fixed.setdefault(int(off, 16), (4, 'vptr', 'vtable_%x' % int(off, 16)))
    size = int(c['size'], 16) if c.get('size') else None
    # pick, per offset, the most common access; then drop overlaps (larger count wins)
    best = {}
    for (off, sz, kind), k in cnt.items():
        cur = best.get(off)
        score = k + (0.5 if kind == 'ptr' else 0)
        if not cur or score > cur[2]: best[off] = (sz, kind, score)
    fields = []; taken = []
    for off, (sz, kind, name) in sorted(fixed.items()):
        fields.append([off, sz, kind, name]); taken.append((off, off + sz))
    for off, (sz, kind, score) in sorted(best.items(), key=lambda x: -x[1][2]):
        if any(a < off + sz and off < b for a, b in taken): continue
        if size and off + sz > size: continue
        fields.append([off, sz, kind, 'f_%x' % off]); taken.append((off, off + sz))
    fields.sort()
    end = max([o + s for o, s, _, _ in fields] + [8])
    out[n] = {'size': max(size or 0, (end + 3) & ~3), 'size_known': bool(size), 'fields': fields,
              'methods': sorted(set(methods.get(n, [])))}
json.dump(out, open(sys.argv[3], 'w'), indent=1)
print(len(out), 'classes;', sum(len(v['fields']) for v in out.values()), 'fields;',
      sum(len(v['methods']) for v in out.values()), 'methods with this-pointer')
b = out['SideScrollingBalloon']; print('SideScrollingBalloon size', hex(b['size']), len(b['fields']), 'fields, e.g.', [(hex(o), s, k, nm) for o, s, k, nm in b['fields'][:8]])
