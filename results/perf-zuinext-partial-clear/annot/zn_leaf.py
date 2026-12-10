import gzip,sys,collections,re
f=sys.argv[1]; tot=0; main=0; c=collections.Counter(); chains=collections.Counter()
stk=[]
def flush():
    global tot,main
    if not stk: return
    tot+=1
    # leaf frames sharing same address = inline chain
    addr=stk[0][0]
    inl=[s for a,s in stk if a==addr]
    if any(s.startswith('zuiNext') for s in inl):
        # outermost real function symbol with offset
        c[inl[-1]]+=1
        chains[' < '.join(re.sub(r'\+0x[0-9a-f]+','',s) for s in inl)]+=1
for line in gzip.open(f,'rt'):
    if line.startswith('valkey-server') or (line and not line[0].isspace() and line.strip()):
        flush(); stk=[]; hdr=line; continue
    m=re.match(r'\s+([0-9a-f]+)\s+(\S+)',line)
    if m: stk.append((m.group(1),m.group(2)))
flush()
print('total',tot,'zuiNext-leaf',sum(c.values()))
for k,v in chains.most_common(15): print(v,k)
print('-- offsets')
for k,v in sorted(c.items(),key=lambda x:-x[1])[:40]: print(v,k)
