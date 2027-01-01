import struct,sys,collections
d=open(sys.argv[1],'rb').read()
# Codebereiche: 4-KB-Bloecke mit vielen l.jr r9 / l.nop / l.jal
best=None
for off in range(4):
    n=0
    for i in range(off,len(d)-4,4):
        if d[i:i+4]==b'\x00\x48\x00\x44': n+=1
    print('jr r9 ausgerichtet auf',off,n)
c=collections.Counter(); code=0
for b in range(0,len(d)-4096,4096):
    w=struct.unpack_from('<1024I',d,b)
    if sum(x==0x44004800 for x in w)<4: continue
    code+=1
    for x in w:
        op=x>>26
        if op==0x38: c['38:%03x'%(x&0x3cf)]+=1
        elif op==0x2e: c['2e:%x'%(x>>6&3)]+=1
        elif op==0x2f: c['2f:%x'%(x>>21&31)]+=1
        elif op==0x39: c['39']+=1
        else: c['%02x'%op]+=1
print(code,'Codebloecke'); print(sorted(c.items(),key=lambda t:-t[1])[:70])
