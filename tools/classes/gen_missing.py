# List addresses reachable only through data tables (vtables, factory table,
# pointer-to-member state tables) that Ghidra has not made into functions yet.
import json, struct
fa = {int(l.split(',')[0], 16) for l in open('out2/functions.csv').read().splitlines()[1:]}
vt = json.load(open('vt.json')); cl = json.load(open('classes.json'))
targets = set()
for t in vt: targets |= set(t['fns'])
for c in cl: targets |= {c['fn1'], c['fn2'], c['create']}
rom = open('romwork/cg.gba', 'rb').read()
for o in range(0x6a000, 0x6e000, 4):
    if struct.unpack_from('<I', rom, o)[0] == 0xffff0000:
        f = struct.unpack_from('<I', rom, o + 4)[0]
        if 0x08000000 <= f < 0x08070000: targets.add(f)
missing = sorted(t for t in targets if t and 0x08000000 <= t < 0x08070000 and (t & ~1) not in fa)
open('missing.txt', 'w').write('\n'.join(hex(m) for m in missing) + '\n')
print(len(missing), 'table targets are not functions yet')
