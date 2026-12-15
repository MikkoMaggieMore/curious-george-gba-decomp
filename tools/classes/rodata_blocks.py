# Parse the .rodata string area into class blocks:
#   "ClassName\0" <ptr to ClassName> [PMF PMF PMF] "State1\0" [PMF PMF PMF] "State2\0" ...
# PMF = {s16 delta=0, s16 index=-1, u32 fn}. Each triple belongs to the state name after it.
import struct, json, sys
rom = open(sys.argv[1], 'rb').read()
W = lambda o: struct.unpack_from('<I', rom, o)[0]
LO, HI = 0x6a000, 0x6e000
o = LO; items = []
while o < HI:
    w = W(o)
    if w == 0xffff0000 and 0x08000000 <= W(o+4) < 0x08070000:
        items.append(('pmf', W(o+4))); o += 8; continue
    if 0x0806a000 <= w < 0x0806e000 and W(o) == 0x08000000 + o - (0x08000000 + o - w):
        items.append(('ptr', w)); o += 4; continue
    if 0x20 <= rom[o] < 0x7f:
        e = rom.index(b'\0', o); s = rom[o:e].decode('latin1')
        if len(s) >= 3 and s.isprintable():
            items.append(('str', s, 0x08000000 + o)); o = (e + 4) & ~3; continue
    o += 4
blocks = []; cur = None; pend = []
for i, it in enumerate(items):
    if it[0] == 'str':
        nxt = items[i+1] if i+1 < len(items) else None
        if nxt and nxt[0] == 'ptr' and nxt[1] == it[2]:
            cur = {'class': it[1], 'name_addr': it[2], 'states': []}; blocks.append(cur); pend = []
        elif it[1].endswith('State') or it[1] in ('FlyingToHUD','PickedUp','Active'):
            if cur is not None and len(pend) >= 3:
                cur['states'].append({'name': it[1], 'name_addr': it[2], 'handlers': pend[-3:]})
            pend = []
        else:
            pend = []
    elif it[0] == 'pmf':
        pend.append(it[1])
json.dump(blocks, open(sys.argv[2], 'w'), indent=1)
print(len(blocks), 'class blocks,', sum(len(b['states']) for b in blocks), 'states')
for b in blocks: print('%-34s %2d states  %s' % (b['class'], len(b['states']), ', '.join(s['name'] for s in b['states'][:4])))
