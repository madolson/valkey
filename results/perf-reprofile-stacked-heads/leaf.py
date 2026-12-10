import gzip,collections,re,sys
path,sym=sys.argv[1],sys.argv[2]
c=collections.Counter(); tot=0; head=None; first=None
with gzip.open(path,"rt",errors="replace") as f:
    for line in f:
        if not line.startswith("\t") and line.strip():
            head=line; first=None; continue
        if head and line.startswith("\t") and first is None:
            first=line.strip()
            if head.split()[0]=="valkey-server":
                tot+=1
                m=re.match(r"([0-9a-f]+) (\S+)\+0x([0-9a-f]+)",first)
                if m and m.group(2).startswith(sym): c[(m.group(1),m.group(2))]+=1
s=sum(c.values()); print(f"{sym}: {100*s/tot:.2f}% of main-thread samples")
for (ip,s_),n in c.most_common(8): print(f"  {int(ip,16)+0x400000:x} {s_} {100*n/tot:.2f}%")
