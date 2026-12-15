# Find runs of >=3 consecutive words that are Thumb code pointers into the code region (vtable / jump-table candidates)
import struct,sys
d=open(sys.argv[1],'rb').read()
w=struct.unpack('<%dI'%(len(d)//4),d)
isptr=lambda x: 0x08000000<=x<0x08070000 and (x&1)==1
runs=[];i=0
while i<len(w):
  if isptr(w[i]):
    j=i
    while j<len(w) and isptr(w[j]): j+=1
    if j-i>=3: runs.append((0x08000000+i*4,j-i))
    i=j
  else: i+=1
print('runs',len(runs)); 
from collections import Counter
print('length histogram',sorted(Counter(n for _,n in runs).items())[:20])
for a,n in runs[:15]: print(hex(a),n)
# runs preceded by two zero words (old g++ vtable: offset, typeinfo) ?
z=sum(1 for a,n in runs if w[(a-0x08000000)//4-1]==0 and w[(a-0x08000000)//4-2]==0)
print('preceded by 2 zero words:',z)
