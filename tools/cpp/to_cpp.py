# Convert Ghidra pseudo-C (exported per function) into C++ source grouped by class.
#   python3 to_cpp.py <decomp src dir> <final_classes.json> <fields.json> <out root>
import json, re, glob, os, sys
from collections import defaultdict
SRC, CLS, FLD, OUT = sys.argv[1:5]
C = json.load(open(CLS)); F = json.load(open(FLD))
funcs = []
FNAME = {}
_csv = os.path.join(os.path.dirname(SRC.rstrip('/')), 'functions.csv')
if os.path.exists(_csv):
    for ln in open(_csv).read().splitlines()[1:]:
        a, n = ln.split(',')[:2]; FNAME[int(a, 16)] = n
for f in sorted(glob.glob(SRC + '/rom_*.c')):
    t = open(f).read()
    for m in re.finditer(r'^// (\S+) @ 0x([0-9a-f]+) \((\w+), (\d+) bytes, (\d+) callers\)\n(.*?)(?=^// \S+ @ 0x|\Z)', t, re.S | re.M):
        funcs.append({'name': m.group(1), 'addr': int(m.group(2), 16), 'isa': m.group(3), 'size': int(m.group(4)),
                      'callers': int(m.group(5)), 'text': m.group(6).strip()})
# ---------------------------------------------------------------- helpers
def split_args(s):
    out, depth, cur = [], 0, ''
    for ch in s:
        if ch in '([': depth += 1
        elif ch in ')]': depth -= 1
        if ch == ',' and depth == 0: out.append(cur.strip()); cur = ''
        else: cur += ch
    if cur.strip(): out.append(cur.strip())
    return out
def find_close(s, i):  # s[i] == '(' -> index of matching ')'
    d = 0
    for k in range(i, len(s)):
        if s[k] == '(': d += 1
        elif s[k] == ')':
            d -= 1
            if d == 0: return k
    return -1
HELPERS = {
    'FUN_08052aa8': 'Pool_Alloc', 'FUN_08052abc': 'Pool_Free', 'FUN_0804f7fc': 'memset',
    'FUN_08067190': 'Bios_Div', 'FUN_08067194': 'Bios_Mod', 'FUN_08052ad0': 'Entity_Kill',
    'FUN_08005840': 'SendMessageToTargets',
}
TYPES = [(r'\bundefined1\b', 'u8'), (r'\bundefined2\b', 'u16'), (r'\bundefined4\b', 'u32'), (r'\bundefined8\b', 'u64'),
         (r'\bundefined\b', 'u8'), (r'\bbyte\b', 'u8'), (r'\buchar\b', 'u8'), (r'\bushort\b', 'u16'), (r'\buint\b', 'u32'),
         (r'\bulonglong\b', 'u64'), (r'\blonglong\b', 's64'), (r'\bdword\b', 'u32'), (r'\bword\b', 'u16')]
PIECE = re.compile(r'(\b[A-Za-z_]\w*(?:(?:->|\.)[A-Za-z_]\w*)*)\._(\d+)_(\d+)_')
def piece(m):
    var, off, n = m.group(1), int(m.group(2)), int(m.group(3))
    ty = {1: 'u8', 2: 'u16', 4: 'u32'}.get(n, 'u64')
    return '(%s)%s' % (ty, var) if off == 0 else '(%s)(%s >> %d)' % (ty, var, off * 8)
def is_this(expr, cls):
    e = expr.strip()
    return e == 'this' or re.fullmatch(r'\((?:\w+) \*\)this', e) is not None
def ancestors(n):
    out = []
    while C.get(n, {}).get('cxx_base'): n = C[n]['cxx_base']; out.append(n)
    return out
def rewrite_calls(body, cls):
    # Class::method(obj, args) -> method(args) / obj->Class::method(args)
    out, i = '', 0
    pat = re.compile(r'\b([A-Za-z_]\w*)::(~?[A-Za-z_]\w*)\(')
    while True:
        m = pat.search(body, i)
        if not m: out += body[i:]; break
        k, meth = m.group(1), m.group(2)
        if k not in C or meth in ('Create', 'TypeId'):
            out += body[i:m.end()]; i = m.end(); continue
        close = find_close(body, m.end() - 1)
        args = split_args(body[m.end():close])
        inner = rewrite_calls(', '.join(args[1:]), cls) if len(args) > 1 else ''
        if args and cls and is_this(args[0], cls) and (k == cls or k in ancestors(cls)):
            call = ('%s::%s(%s)' % (k, meth, inner)) if k != cls else '%s(%s)' % (meth, inner)
        elif args:
            obj = rewrite_calls(args[0], cls)
            call = '(%s)->%s::%s(%s)' % (obj, k, meth, inner)
        else:
            call = '%s::%s()' % (k, meth)
        out += body[i:m.start()] + call; i = close + 1
    return out

SLOT_NAMES = {2: 'Destroy', 13: 'GetClassName', 14: 'Cast'}
def slot_name(off):
    if (off - 8) % 8: return 'vfunc_at_0x%x' % off
    k = (off - 8) // 8
    return SLOT_NAMES.get(k, 'vf%02X' % k)
VPAT = re.compile(r'^(?P<obj>.+?) \+ \*\(short \*\)\(\*\(int \*\)\((?P<obj2>.+?) \+ (?P<vp>0x[0-9a-f]+|\d+)\) \+ (?P<off>0x[0-9a-f]+|\d+)\)$')
VPAT0 = re.compile(r'^(?P<obj>.+?) \+ \(int\)\*\(short \*\)\(\*\(int \*\)\((?P<obj2>.+?) \+ (?P<vp>0x[0-9a-f]+|\d+)\) \+ (?P<off>0x[0-9a-f]+|\d+)\)$')
def strip_paren(e):
    e = e.strip()
    while e.startswith('(') and find_close(e, 0) == len(e) - 1: e = e[1:-1].strip()
    return e
def vmatch(a):
    a = strip_paren(a)
    m = VPAT.match(a) or VPAT0.match(a)
    if not m or strip_paren(m.group('obj')) != strip_paren(m.group('obj2')): return None
    obj = strip_paren(m.group('obj')); vp = int(m.group('vp'), 0); off = int(m.group('off'), 0)
    return obj, vp, off
def rewrite_callvia(body):
    out, i = '', 0
    pat = re.compile(r'\b_call_via_r(\d+)\(')
    while True:
        m = pat.search(body, i)
        if not m: out += body[i:]; break
        n = int(m.group(1)); close = find_close(body, m.end() - 1)
        if close < 0: out += body[i:]; break
        args = [rewrite_callvia(a) for a in split_args(body[m.end():close])]
        tgt = args.pop(n) if n < len(args) else None
        call = None
        for j, a in enumerate(args[:2]):
            v = vmatch(a)
            if v:
                obj, vp, off = v
                rest = args[j + 1:]
                if j == 1: rest = ['/*result*/ ' + args[0]] + rest
                arrow = '->' if vp == 4 else '->vptr_%x->' % vp
                o = obj if re.fullmatch(r'[\w.>-]+', obj) and '->' not in obj else '(' + obj + ')'
                if o.startswith('(') or re.fullmatch(r'\w+', obj): pass
                call = '%s%s%s(%s)' % (o if vp == 4 else o, arrow if vp == 4 else '/*vptr+0x%x*/->' % vp, slot_name(off), ', '.join(rest))
                break
        if call is None:
            if tgt is not None: call = 'invoke(%s)(%s)' % (tgt, ', '.join(args))
            else: call = 'call_via_r%d(%s)' % (n, ', '.join(args))
        out += body[i:m.start()] + call; i = close + 1
    return out

# Old g++ pointer-to-member call, inlined at every use:
#   if (idx < 1) fn = pmf.fn; else { fn = vtable[idx].fn; delta += vtable[idx].delta; } fn(this + delta, ...)
# The record is {s16 delta; s16 index; fn} and the fn field is named f_<x>, so the
# record starts at x - 4.
FNLOAD = r'(?P<t>\w+) = (?:(?P<o1>[\w]+)->f_(?P<fn>[0-9a-f]+)|\*\(u32 \*\)\((?P<o2>\w+) \+ (?P<fn2>0x[0-9a-f]+|\d+)\));\n'
PMF_A = re.compile(r'(?P<ind>[ \t]*)if \((?P<v>\w+) != 0\) \{\n\s*if \(\(int\)(?P=v) < 1\) \{\n\s*' + FNLOAD + r'\s*\}\n\s*else \{.*?\n\s*invoke\((?:\(u32\))?(?P=t)\)\([^;]*\);\n(?:[ \t]*\w+ = extraout_r\w+;\n)?(?P=ind)\}\n', re.S)
PMF_B = re.compile(r'(?P<ind>[ \t]*)if \(\(int\)(?P<v>\w+) < 1\) \{\n\s*' + FNLOAD + r'\s*\}\n\s*else \{.*?\n\s*invoke\((?:\(u32\))?(?P=t)\)\([^;]*\);\n', re.S)
def fold_pmf(t):
    def rep(m):
        if m.group('fn'):
            o = m.group('o1'); rec = int(m.group('fn'), 16) - 4
            return '%sCallPmf(%s, &%s->f_%x);  // pointer-to-member at +0x%x\n' % (m.group('ind'), o, o, rec, rec)
        o = m.group('o2'); rec = int(m.group('fn2'), 0) - 4
        return '%sCallPmf(%s, %s + 0x%x);  // pointer-to-member at +0x%x\n' % (m.group('ind'), o, o, rec, rec)
    for _ in range(4):
        t2 = PMF_B.sub(rep, PMF_A.sub(rep, t))
        if t2 == t: break
        t = t2
    # the index load that fed the folded dispatch
    t = re.sub(r'^[ \t]*\w+ = \(u32\)(?:\*\(short \*\)\([^;]*\)|[\w>-]+->f_[0-9a-f]+);\n(?=[ \t]*CallPmf\()', '', t, flags=re.M)
    return t

DECL = re.compile(r'^[ \t]+[\w ]+?\**\s*\**(\w+)(?:\[\w+\])?;\n', re.M)
def drop_dead(body):
    for _ in range(4):
        changed = False
        for m in list(re.finditer(r'^[ \t]+(\w+) = ([^;{}]*);\n', body, re.M)):
            v, e = m.group(1), m.group(2)
            if '(' in e and re.search(r'\w\s*\(', e.replace('(u32)', '').replace('(int)', '').replace('(short)', '')): continue
            if len(re.findall(r'\b%s\b' % re.escape(v), body)) == 2:  # declaration + this assignment
                body = body.replace(m.group(0), '', 1); changed = True
        head, sep, rest = body.partition('\n  \n')
        if sep:
            head += '\n'; sep = '  \n'
            for m in list(DECL.finditer(head)):
                v = m.group(1)
                if not re.search(r'\b%s\b' % re.escape(v), rest): head = head.replace(m.group(0), '', 1); changed = True
            body = head + sep + rest
        if not changed: break
    body = re.sub(r'\{\n  \n', '{\n', body)
    return body

VT_TYPED = re.compile(r'invoke\(\*\(u32 \*\)\(\(int\)(?P<o>[\w>.-]+?)->vtable \+ (?P<fo>0x[0-9a-f]+)\)\)\(\(u32\)\(&(?P=o)->field_0x0 \+ \*\(short \*\)\(\(int\)(?P=o)->vtable \+ (?P<do>0x[0-9a-f]+)\)\)(?P<rest>(?:, [^;]*)?)\)')
def fold_typed_vcall(t):
    def rep(m):
        if int(m.group('fo'), 16) != int(m.group('do'), 16) + 4: return m.group(0)
        rest = m.group('rest')[2:] if m.group('rest') else ''
        return '%s->%s(%s)' % (m.group('o'), slot_name(int(m.group('do'), 16)), rest)
    return VT_TYPED.sub(rep, t)

def clean(text, cls=None, meth=None):
    t = text
    t = re.sub(r'/\* WARNING: [^*]*\*/\n?', '', t)
    t = re.sub(r'^\s*u?\w+ in_lr;\n', '', t, flags=re.M)
    t = re.sub(r'^\s*undefined4 in_lr;\n', '', t, flags=re.M)
    t = re.sub(r'return in_lr;', 'return;', t)
    t = re.sub(r'CONCAT44\(in_lr,\s*([^()]*(?:\([^()]*\))*[^()]*)\)', r'\1', t)
    for a, b in TYPES: t = re.sub(a, b, t)
    t = PIECE.sub(piece, t)
    t = re.sub(r'\bDAT_([0-9a-f]{8})\b', r'g_\1', t)
    t = re.sub(r'\bPTR_([A-Za-z0-9_]+)', r'ptr_\1', t)
    for k, v in HELPERS.items(): t = re.sub(r'\b%s\b' % k, v, t)
    t = rewrite_callvia(t)
    t = fold_pmf(t)
    t = fold_typed_vcall(t)
    def fnref(m):
        v = int(m.group(0), 16); a = v & ~1
        if a in FNAME and (v & 1 or a < 0x08000000 or True):
            n = FNAME[a]
            return '&' + n if not n.startswith(('FUN_', 'thunk_')) else '&' + n
        return m.group(0)
    t = re.sub(r'\b0x0?[83]0[0-9a-f]{5}\b', fnref, t)
    # old g++ pointer-to-member constants {0, -1, fn}: delta/index word is 0xffff0000
    t = re.sub(r'([\w)]) = 0xffff0000;', r'\1 = PMF_NONVIRTUAL;  /* {delta 0, index -1} */', t)
    return t
# ---------------------------------------------------------------- per function
def convert(fn):
    name, text = fn['name'], fn['text']
    cls = meth = None
    if '::' in name:
        cls, meth = name.split('::', 1)
        if cls not in C: cls = meth = None
    plate = ''
    pm = re.match(r'(/\*.*?\*/)\s*', text, re.S)
    if pm: plate = pm.group(1); text = text[pm.end():]
    brace = text.find('{')
    sig, body = text[:brace].strip(), text[brace:]
    sig = ' '.join(sig.split())
    body = clean(body, cls, meth)
    sig = clean(sig)
    if cls:
        # drop explicit this parameter
        po = sig.find('(' , sig.find(meth))
        pc = find_close(sig, po)
        params = split_args(sig[po + 1:pc])
        if params and re.search(r'\bthis$', params[0]): params = params[1:]
        if params == ['void']: params = []
        head = sig[:po]
        ret = head[:head.rfind(name)].strip() if name in head else head.rsplit(' ', 1)[0]
        ps = ', '.join(params)
        if meth == cls or meth == '~' + cls:
            sig = '%s::%s(%s)' % (cls, meth, ps)
            body = re.sub(r'\n\s*return \(\w+\)this;\n', '\n', body)
            body = re.sub(r'return (\(\w+\))?this;', 'return;', body)
        else:
            sig = '%s %s::%s(%s)' % (ret, cls, meth, ps)
            if 'const char' in ret and meth == 'GetClassName': sig += ' const'
    body = rewrite_calls(body, cls)
    if cls and meth == cls:
        for b in ancestors(cls):
            bc = re.search(r'\n[ \t]*%s::%s\((.*?)\);\n' % (b, b), body, re.S)
            if bc:
                sig += '\n    : %s(%s)' % (b, ' '.join(bc.group(1).split()))
                body = body[:bc.start()] + '\n' + body[bc.end():]
                break
    if cls and meth == 'Create':
        body = re.sub(r'(\w+) = \(%s \*\)Pool_Alloc\((\w+)\);\n(\s*)(\w+) = %s\(\1,?(.*?)\);\n' % (cls, cls),
                      lambda m: '%s = new (Pool_Alloc(%s)) %s(%s);\n' % (m.group(4), m.group(2), cls, m.group(5).strip()), body, flags=re.S)
    if cls:
        own = {f['name'].split('::', 1)[1] for f in funcs if f['name'].startswith(cls + '::')}
        body = re.sub(r'(?<![\w:>.])(\w+)\(this,?', lambda m: m.group(1) + '(' if m.group(1) in own else m.group(0), body)
    body = drop_dead(body)
    body = re.sub(r'\n  return;\n\}$', '\n}', body.rstrip())
    hdr = '// %s  [ROM 0x%08x, %s, %d bytes]' % (name, fn['addr'], fn['isa'], fn['size'])
    if plate:
        p = ' '.join(plate.strip('/* ').split())
        if p: hdr += '\n// ' + p
    return hdr + '\n' + sig + '\n' + body + '\n'
# ---------------------------------------------------------------- grouping
tu = {}
for n, c in C.items():
    lo = [int(c[k], 16) for k in ('cast',) if c.get(k)]
    hi = [int(c[k], 16) for k in ('gettype', 'getname') if c.get(k)]
    if lo and hi: tu[n] = (lo[0], max(hi) + 8)
named_addrs = defaultdict(list)
for fn in funcs:
    if '::' in fn['name'] and fn['name'].split('::')[0] in C: named_addrs[fn['name'].split('::')[0]].append(fn['addr'])
def home(fn):
    if '::' in fn['name'] and fn['name'].split('::')[0] in C: return 'game/' + fn['name'].split('::')[0]
    for n, (lo, hi) in tu.items():
        if lo <= fn['addr'] <= hi: return 'game/' + n
    a = fn['addr']
    if a < 0x03008000: return 'iwram/iwram_code'
    if a >= 0x08050000: return 'engine/engine_%05x' % ((a - 0x08000000) & ~0x3fff)
    return 'game/unsorted_%05x' % ((a - 0x08000000) & ~0x3fff)
files = defaultdict(list)
for fn in funcs: files[home(fn)].append(fn)
os.makedirs(OUT, exist_ok=True)
stats = defaultdict(int)
for rel, fns in files.items():
    path = os.path.join(OUT, rel + '.cpp'); os.makedirs(os.path.dirname(path), exist_ok=True)
    cls = rel.split('/', 1)[1] if rel.startswith('game/') and rel.split('/', 1)[1] in C else None
    lines = ['// %s' % (('Class ' + cls) if cls else rel),
             '// Converted from Ghidra output by tools/cpp/to_cpp.py. Readable C++, not yet compilable:',
             '// argument and local types are the decompiler\'s, unnamed fields are f_<offset>,',
             '// unnamed functions are FUN_<address>, globals are g_<address>.',
             '#include "game/classes.hpp"', '#include "ghidra_compat.hpp"', '']
    if cls: lines += ['namespace game {', '']
    for fn in sorted(fns, key=lambda x: x['addr']):
        try: lines.append(convert(fn)); stats['ok'] += 1
        except Exception as e: lines.append('// conversion failed for %s: %s\n' % (fn['name'], e)); stats['fail'] += 1
    if cls: lines += ['}  // namespace game', '']
    open(path, 'w').write('\n'.join(lines))
print(len(funcs), 'functions ->', len(files), 'files;', dict(stats))
