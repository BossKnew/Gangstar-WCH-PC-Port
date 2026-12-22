from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
import struct,sys,re
from game_inputs import LIBRARY, apk_member
b=apk_member(LIBRARY)
m=Cs(CS_ARCH_ARM,CS_MODE_THUMB)
sym={}
for file in ('build/symbols.txt','build/plt.txt'):
    for line in open(file):
        a,l,n=line.strip().split(' ',2)
        sym[int(a,16)&~1]=(n,int(l,16))
for r in sys.argv[1:]:
    a,*tail=r.split(':')
    if not re.fullmatch('[0-9a-fA-F]+',a):
        a=next(k for k,v in sym.items() if a in v[0])
    else:a=int(a,16)&~1
    n=int(tail[0],16) if tail else sym.get(a,('',128))[1]
    for i,_,op,s in m.disasm_lite(b[a:a+n],a):
        if i in sym:print(sym[i][0])
        if op in ('bl','blx','b') and s.startswith('#'):s+=' '+sym.get(int(s[1:],0),('',))[0]
        if '[pc,' in s:s+=' => %08x'%struct.unpack_from('<I',b,((i+4)&~3)+int(s.split('#')[-1].rstrip(']'),0))[0]
        print(f'{i:06x} {op:6s} {s}')
