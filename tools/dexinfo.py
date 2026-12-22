import struct,re,sys
from game_inputs import apk_member
b=apk_member('classes.dex')
def records(offset,fmt):
    n,p=struct.unpack_from('<II',b,offset)
    return [struct.unpack_from('<'+fmt,b,p+i*struct.calcsize('<'+fmt)) for i in range(n)]
def variable(p):
    a=0
    for j in range(0,35,7):
        v=b[p];p+=1;a|=(v&127)<<j
        if v<128:return a,p
def txt(p):
    p=variable(p)[1]
    return b[p:b.index(0,p)].decode('utf-8','replace')
st=[txt(p) for p, in records(56,'I')]
types=[st[n] for n, in records(64,'I')]
proto=[st[s] for s,t,a in records(72,'III')]
me=[types[c].split('/')[-1][:-1]+'.'+st[n]+' '+proto[p] for c,p,n in records(88,'HHI')]
fields=[types[c].split('/')[-1][:-1]+'.'+st[n] for c,p,n in records(80,'HHI')]
for c,_,_,_,_,_,p,_ in records(96,'IIIIIIII'):
    if not p:continue
    sizes=[]
    for i in range(4):
        v,p=variable(p);sizes.append(v)
    for i in range(2*sum(sizes[:2])):_,p=variable(p)
    for total in sizes[2:]:
        mid=0
        for i in range(total):
            v,p=variable(p);mid+=v;flags,p=variable(p);code,p=variable(p)
            if not re.search(sys.argv[1],me[mid],re.I):continue
            print(mid,me[mid],hex(flags),hex(code))
            if not code or len(sys.argv)<3:continue
            size=struct.unpack_from('<I',b,code+12)[0]
            data=struct.unpack_from('<%dH'%size,b,code+16)
            for k in range(0,size,8):
                print('  %04x'%k,' '.join('%04x'%n for n in data[k:k+8]),end=' ')
                for j in range(k,min(k+8,size-1)):
                    op=data[j]&255
                    ar=me if 0x6e<=op<=0x78 else st if op==0x1a else fields if 0x52<=op<=0x6d else []
                    if data[j+1]<len(ar):print(ar[data[j+1]],end=' ')
                print()
