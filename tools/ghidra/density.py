import struct,sys
d=open(sys.argv[1],'rb').read()
h=struct.unpack('<%dH'%(len(d)//2),d)
blk=0x10000
for b in range(0,len(d),blk):
  s=b//2; e=(b+blk)//2
  bl=sum(1 for i in range(s,e-1) if (h[i]&0xF800)==0xF000 and (h[i+1]&0xF800)==0xF800)
  push=sum(1 for i in range(s,e) if (h[i]&0xFF00)==0xB500)
  bx=sum(1 for i in range(s,e) if h[i]==0x4770)
  print(hex(0x08000000+b), bl, push, bx)
