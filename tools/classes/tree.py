import json
c = json.load(open('final_classes.json'))
def anc(n):
    out = []
    while n in c and c[n].get('cxx_base'):
        n = c[n]['cxx_base']; out.append(n)
        if len(out) > 20: break
    return out
bad = []
for n, x in c.items():
    p = x.get('rtti_parent')
    if p and p not in anc(n): bad.append((n, p, anc(n)))
direct = sum(1 for n, x in c.items() if x.get('rtti_parent') and x['rtti_parent'] == x.get('cxx_base'))
print('RTTI parent is an ancestor for all classes:', not bad, bad, '| equals direct base for', direct)
kids = {}
for n, x in c.items():
    if x.get('cxx_base'): kids.setdefault(x['cxx_base'], []).append(n)
def show(n, d=0):
    x = c.get(n, {})
    tag = []
    if x.get('size'): tag.append('size ' + x['size'])
    if x.get('factory_name') and x['factory_name'] != n: tag.append('factory "%s"' % x['factory_name'])
    if x.get('aliases'): tag.append('also "%s"' % '", "'.join(x['aliases']))
    if x.get('inferred_name'): tag.append('name inferred')
    if not x.get('type_id') and not x.get('inferred_name'): tag.append('no own RTTI')
    print('  ' * d + n + ('  [' + ', '.join(tag) + ']' if tag else ''))
    for k in sorted(kids.get(n, [])): show(k, d + 1)
show('EngineObject')
print('not in tree:', [n for n in c if n != 'EngineObject' and not c[n].get('cxx_base')])
