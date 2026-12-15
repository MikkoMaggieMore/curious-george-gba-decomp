# Emit include/game/classes.hpp and docs/classes.md from the recovered class table.
import json, sys
C = json.load(open('final_classes.json')); L = json.load(open('class_layout.json'))
VN = json.load(open('vtnames.json')); R = json.load(open('rtti.json'))
out_hpp, out_md = sys.argv[1], sys.argv[2]
order, seen = [], set()
def visit(n):
    if n in seen or n not in C: return
    if C[n].get('cxx_base'): visit(C[n]['cxx_base'])
    seen.add(n); order.append(n)
for n in sorted(C): visit(n)
classes = [n for n in order if C[n].get('primary_vtable')]
def h(x): return '0x%08x' % int(x, 16) if x else '?'
SPECIAL = {13: 'GetClassName', 14: 'Cast'}
hp = []
w = hp.append
w('// Class hierarchy recovered from the ROM (see docs/classes.md for how).')
w('// Names come from the game\'s own type-name strings and factory table, except')
w('// EngineObject / EngineListObject, whose names are inferred.')
w('//')
w('// Declarations only: virtual slots appear in vtable order with their ROM')
w('// addresses. Slots whose purpose is unknown are named vfNN, and their')
w('// signatures are placeholders (void()). Object sizes come from the factory')
w('// allocation. The original was built with g++ 2.95 (vptr at +4, vtable entries')
w('// {s16 delta, s16 index, fn}), so a modern compiler will not reproduce the exact')
w('// memory layout from this header.')
w('#pragma once')
w('#include "gba/hardware.hpp"')
w('')
w('namespace game {')
w('')
w('using TypeId = const void*;  // address of a class\'s kTypeName')
w('')
for n in classes:
    c = C[n]; lay = L.get(n, {'slots': [], 'states': []})
    base = c.get('cxx_base')
    w('// ' + '-' * 74)
    info = []
    if c.get('factory_name'):
        fac = '"%s"' % c['factory_name'] + (' (also "%s")' % '", "'.join(c['aliases']) if c.get('aliases') else '')
        info.append('factory name %s, entry %s' % (fac, h(c.get('factory_entry'))))
    if c.get('size'): info.append('sizeof = %s (factory allocation)' % c['size'])
    info.append('vtable %s, vptr at this+%s' % (h(c['primary_vtable']), c.get('vptr_offset', '?')))
    if lay.get('secondary_vtables'): info.append('own secondary vtables (multiple inheritance): ' + ', '.join('this+%s -> %s' % (o, v) for o, v in lay['secondary_vtables']))
    if c.get('ctor'): info.append('ctor %s' % h(c['ctor']) + ('; dtor ' + ', '.join(h(d) for d in c['dtors']) if c.get('dtors') else ''))
    if c.get('create'): info.append('Create %s' % h(c['create']))
    if c.get('rtti_parent') and c['rtti_parent'] != base: info.append('RTTI declares parent %s (C++ base from constructor: %s)' % (c['rtti_parent'], base))
    if not c.get('type_id') and not c.get('inferred_name'): info.append('no type ID of its own: inherits %s\'s Cast/GetClassName' % (c.get('rtti_class_inherited') or base))
    if c.get('inferred_name'): info.append('NAME INFERRED: ' + c.get('note', ''))
    if c.get('entity_ctor_inlined'): info.append('Entity constructor inlined into ctor')
    for i in info: w('// ' + i)
    w('class %s%s {' % (n, ' : public ' + base if base else ''))
    w(' public:')
    if c.get('type_id'):
        w('    static const char* const kTypeName;  // %s -> "%s"' % (h(c['type_id']), n))
        if c.get('gettype'): w('    static TypeId GetTypeId();  // %s' % h(c['gettype']))
    if c.get('ctor'): w('    %s();  // %s (real parameters not yet recovered)' % (n, h(c['ctor'])))
    if c.get('create'): w('    static Entity* Create();  // %s' % h(c['create']))
    for s in lay['slots']:
        i, k, f = s['slot'], s['kind'], '0x%08x' % (int(s['fn'], 16) & ~1)
        if k == 'inherited': continue
        root = base is None
        if i == 2:
            if k == 'pure': w('    virtual ~%s() = 0;  // slot 2: pure in this class' % n)
            else: w('    %s~%s()%s;  // slot 2: %s' % ('virtual ' if root else '', n, '' if root else ' override', f))
            continue
        name = SPECIAL.get(i, 'vf%02X' % i)
        sig = {13: ('const char*', '() const'), 14: ('void*', '(TypeId id)')}.get(i, ('void', '()'))
        if k == 'pure': w('    virtual %s %s%s = 0;  // slot %d' % (sig[0], name, sig[1], i))
        elif k == 'new': w('    virtual %s %s%s;  // slot %d: %s' % (sig[0], name, sig[1], i, f))
        else: w('    %s %s%s override;  // slot %d: %s' % (sig[0], name, sig[1], i, f))
    if lay['states']:
        w('    // State machine states (Enter, Exit, Update are pointer-to-member handlers):')
        for st in lay['states']:
            w('    //   %-30s enter %s  exit %s  update %s' % (st['state'], h(st['enter']), h(st['exit']), h(st['update'])))
    w('};')
    w('')
w('}  // namespace game')
open(out_hpp, 'w').write('\n'.join(hp) + '\n')
# ---- markdown
kids = {}
for n in classes:
    if C[n].get('cxx_base'): kids.setdefault(C[n]['cxx_base'], []).append(n)
md = []
m = md.append
m('# Classes')
m('')
m('The game is C++ with its own RTTI. This page lists the %d classes recovered so far. The names come from the ROM, not from guessing, except the two engine bases marked *inferred*.' % len(classes))
m('`include/game/classes.hpp` declares the same hierarchy in C++.')
m('')
m('## Hierarchy')
m('')
m('```')
def tree(n, d=0):
    c = C[n]; t = []
    if c.get('size'): t.append(c['size'])
    if c.get('inferred_name'): t.append('inferred name')
    elif not c.get('type_id'): t.append('no own RTTI')
    m('  ' * d + n + ('   (' + ', '.join(t) + ')' if t else ''))
    for k in sorted(kids.get(n, [])): tree(k, d + 1)
tree('EngineObject')
m('```')
m('')
m('## How the names were recovered')
m('')
m('1. **The game\'s own RTTI.** Each class defines `static const char* const kTypeName = "ClassName"`. The *address* of that pointer is the class\'s type ID. Three methods use it:')
m('   * `static TypeId GetTypeId()`: `ldr r0, =&kTypeName; bx lr`. It is not virtual.')
m('   * `virtual const char* GetClassName()` (vtable slot 13): `ldr r0, =&kTypeName; ldr r0, [r0]; bx lr`.')
m('   * `virtual void* Cast(TypeId)` (slot 14): returns `this` when the ID matches, and otherwise calls the base class\'s `Cast`. Following that chain gives each class\'s declared parent, all the way up to the root, `Entity`.')
m('')
m('   All 48 type IDs were found, each with exactly one of each method. Any vtable whose slot 13 or 14 holds a class\'s method belongs to that class or to a subclass of it.')
m('2. **The factory table** at `0x0806a818` holds `{name, fn, fn, create}` entries, so a level file can place objects by name. The create function calls a pool allocator with the object size, then the constructor. That names the classes that never declared a type ID of their own (`Toggle`, `PushAction`, …). It also confirms the RTTI names: `"Balloon"` is `SideScrollingBalloon`.')
m('3. **Constructors** install vtables by storing their addresses into the object. The vtables live in `.data`, which is copied from ROM `0x083dc874` to EWRAM at boot. A constructor calls its base constructor first, or has it inlined, which gives the real C++ base class. A destructor stores the same vtables and calls the pool `delete` when `flags & 1`.')
m('4. **Source-file ranges.** `Cast` is the first function in each class\'s source file, and `GetTypeId`/`GetClassName` are the last. That range tells which constructor is the class\'s own, and which state handlers belong to it.')
m('5. **State tables.** Next to each class name in `.rodata` is a list of states. Each state is three g++ pointer-to-member constants `{0, -1, fn}` (Enter, Exit, Update) followed by the state\'s name. A constructor copies one of these into the object\'s current-state record (`+0xfc..+0x114` in `SideScrollingBalloon`). Enter runs right after a switch and Exit runs right before one.')
m('')
m('## Notes and caveats')
m('')
m('* **Two parents per class.** The base class from the constructor and the parent declared in RTTI disagree for some classes. The RTTI parent is always a further ancestor; the source just named a grandparent. One example is `SideScrollingBalloon`: its C++ base is `SideScrollingCreature`, but its RTTI parent is `SideScrollingObject`. Another is `DamagePitBox`: its C++ base is `TriggerBox`, but its RTTI parent is `Entity`. The header uses the constructor base.')
m('* **`Entity` is often inlined.** Many classes have `Entity`\'s constructor inlined into their own. Its vtable store was optimised away because the class\'s own vtable store overwrites it immediately. Those constructors still write `Entity`\'s fields (`+0x1c..+0x28`, including `+0x26 = 0xFFFF`), which is how they were identified.')
m('* **Engine base names are inferred.** `EngineObject` and `EngineListObject` are the two engine base classes under `Entity` (vtables `0x02005afc` and `0x02005a94`). They have no names in the ROM, so their names describe what their constructors do.')
m('* **Abstract slots.** Pure virtual slots point to `__pure_virtual` (`0x08067b34`), which calls `__terminate`. Slot 2, the destructor, is pure in the abstract engine classes and in `Entity`.')
m('* **One class, two names.** `PlayerCutsceneAction` and `TutorialStation` are two factory names for the same class (same create function).')
m('* **Markers.** `StartPosition`, `ScreenReferenceBox` and `CameraRegion` are factory entries with no object class; they look like markers the level loader reads directly.')
m('* **Unowned states.** 51 states, mostly game-flow and screen states such as `TitleScreenState` and `CreditsScreenState`, belong to classes without RTTI. Those classes are not named yet. Their handlers are named `<State>_<Enter|Exit|Update>_<addr>`.')
m('')
m('## Class table')
m('')
m('| Class | Base (C++) | RTTI parent | Factory name | Size | vtable | ctor | States |')
m('| --- | --- | --- | --- | --- | --- | --- | --- |')
for n in sorted(classes):
    c = C[n]
    fac = c.get('factory_name', '') + (' / ' + ' / '.join(c['aliases']) if c.get('aliases') else '')
    m('| `%s` | %s | %s | %s | %s | `%s` | %s | %d |' % (n, c.get('cxx_base', '—'), c.get('rtti_parent') or ('(none)' if not c.get('type_id') else '—'),
      fac, c.get('size', ''), h(c['primary_vtable']), '`%s`' % h(c['ctor']) if c.get('ctor') else '', len(L.get(n, {}).get('states', []))))
open(out_md, 'w').write('\n'.join(md) + '\n')
print('wrote', out_hpp, 'and', out_md, '-', len(classes), 'classes')
