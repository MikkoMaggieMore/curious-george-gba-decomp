# fields.json -> include/game/class_layouts.hpp : one flat struct per class with every
# field seen at a fixed offset from `this` (inherited ones included), padded to offset.
import json, sys
F = json.load(open(sys.argv[1])); C = json.load(open(sys.argv[2])); out = sys.argv[3]
def depth(n):
    d = 0
    while C.get(n, {}).get('cxx_base'): n = C[n]['cxx_base']; d += 1
    return d
L = ['// Field layouts recovered from `this`-relative accesses in each class\'s methods',
     '// (tools/cpp/gen_layouts.py). Names are offsets: f_dc is the field at this+0xdc.',
     '// Where two sizes were seen at one offset, the wider one is declared and the',
     '// others are listed in the comment. vtable* are vtable pointers (primary at +4).',
     '#pragma once', '#include "game/ghidra_compat.hpp"', '', 'namespace game::layout {', '']
for n in sorted(F, key=lambda n: (depth(n), n)):
    v = F[n]; fl = sorted(v['fields'], key=lambda f: (f[0], -f[1]))
    base = C.get(n, {}).get('cxx_base')
    L.append('// %s%s, size %s' % (n, (' : ' + base) if base else '', hex(v['size']) if v.get('size_known') else 'unknown'))
    L.append('struct %s {' % n)
    pos, pad = 0, 0
    i = 0
    while i < len(fl):
        off, sz, ty, nm = fl[i]
        alts = []
        j = i + 1
        while j < len(fl) and fl[j][0] < off + sz:
            alts.append('%s %s @+0x%x' % (fl[j][2], fl[j][3], fl[j][0])); j += 1
        if off > pos: L.append('    u8 _pad%d[0x%x];' % (pad, off - pos)); pad += 1
        cty = {'vptr': 'const void*'}.get(ty, ty)
        if cty not in ('u8', 's8', 'u16', 's16', 'u32', 's32', 'u64', 's64', 'const void*'):
            cty = {1: 'u8', 2: 'u16', 4: 'u32', 8: 'u64'}.get(sz, 'u32')
        L.append('    %s %s;  // +0x%x%s' % (cty, nm, off, ('  also: ' + ', '.join(alts)) if alts else ''))
        pos = off + sz; i = j
    if v.get('size_known') and v['size'] > pos: L.append('    u8 _pad%d[0x%x];' % (pad, v['size'] - pos))
    L += ['} __attribute__((packed));', '']
L += ['}  // namespace game::layout', '']
open(out, 'w').write('\n'.join(L))
print(len(F), 'classes')
