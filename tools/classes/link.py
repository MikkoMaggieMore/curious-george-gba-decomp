import struct, json, bisect, re, sys
rom = open('romwork/cg.gba','rb').read()
vt = json.load(open('vt.json'))
vtaddr = {t['addr'] for t in vt}
funcs = []
for line in open('out2/functions.csv').read().splitlines()[1:]:
    a, name, size = line.split(',')[:3]; funcs.append((int(a,16), name, int(size)))
funcs.sort(); starts = [f[0] for f in funcs]
strs = {}
for line in open('out2/strings.txt'):
    m = re.match(r'([0-9a-f]{8})\s+"(.*)"\s*$', line.strip())
    if m: strs[int(m.group(1),16)] = m.group(2)
def owner(ea):
    i = bisect.bisect_right(starts, ea) - 1
    return funcs[i] if i >= 0 else None
refs = {}  # func start -> {'vt':set,'str':set}
near = 0
for off in range(0, 0x70000, 4):
    w = struct.unpack_from('<I', rom, off)[0]
    kind = None
    if w in vtaddr: kind = 'vt'
    elif 0x02000000 <= w < 0x02006124 and (w - 8) in vtaddr: kind = 'vt8'; near += 1
    elif w in strs: kind = 'str'
    if not kind: continue
    f = owner(0x08000000 + off)
    if not f: continue
    r = refs.setdefault(f[0], {'name': f[1], 'vt': [], 'str': []})
    if kind == 'str': r['str'].append(strs[w])
    else: r['vt'].append(w if kind == 'vt' else w - 8)
print('vt+8 refs:', near)
json.dump({hex(k): v for k, v in refs.items()}, open('refs.json','w'), indent=0)
both = [(k,v) for k,v in refs.items() if v['vt'] and v['str']]
print('funcs referencing vtables:', sum(1 for v in refs.values() if v['vt']), ' with names too:', len(both))
vt_ref = {}
for k,v in refs.items():
    for a in v['vt']: vt_ref.setdefault(a, set()).add(k)
print('vtables referenced from code:', len(vt_ref), 'of', len(vtaddr))
for k,v in sorted(both)[:25]: print(hex(k), [hex(x) for x in sorted(set(v['vt']))], v['str'][:4])
