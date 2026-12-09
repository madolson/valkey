#!/bin/bash
# quick check: ZUNION/SUNION of two 50k sets (100k-member temp), usec_per_call with lazyfree yes vs no
BIN=$1; P=$2; CLI=/home/matolson/perf-valkey/wt/setop-reply-sync-free-base/src/valkey-cli
$BIN --port $P --save '' --appendonly no --daemonize no --dir /tmp/srsf-qc > /tmp/srsf-qc/srv.$P.log 2>&1 &
SP=$!; sleep 1
python3 - $P <<'PY' | $CLI -p $P --pipe > /dev/null
import sys
def r(*a):
    o="*%d\r\n"%len(a)
    for x in a: x=str(x); o+="$%d\r\n%s\r\n"%(len(x),x)
    return o
out=[]
for k,off in (("1",0),("2",50000)):
    for j in range(0,50000,500):
        za=[];sa=[]
        for i in range(j,j+500):
            za+= [i, "m:%012d"%(i+off)]; sa.append("m:%012d"%(i+off))
        out.append(r("ZADD","z"+k,*za)); out.append(r("SADD","s"+k,*sa))
sys.stdout.write("".join(out))
PY
for lf in yes no yes no; do
  $CLI -p $P config set lazyfree-lazy-server-del $lf > /dev/null; $CLI -p $P config resetstat > /dev/null
  for i in $(seq 50); do $CLI -p $P zunion 2 z1 z2 > /dev/null; $CLI -p $P sunion s1 s2 >/dev/null; done
  echo "lazyfree=$lf $($CLI -p $P info commandstats | grep -E 'cmdstat_(zunion|sunion):' | sed 's/,rejected.*//' | tr '\r\n' '  ')"
done
kill $SP; wait $SP 2>/dev/null
