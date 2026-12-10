#!/usr/bin/env bash
# encck.sh RUN [DELAY]: after DELAY s, print OBJECT ENCODING, STRLEN of 3 random keys, DBSIZE and
# used_memory from the running valkey-server on RUN's server host (SSM, vph profile).
set -euo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=${1:?run}; DELAY=${2:-0}; P="--profile vph --region us-west-2"
IID=$(python3 -c "import json; d=json.load(open('$HOME/.vph/runs/$RUN/state.json')); print([h['id'] for h in d['hosts'] if h['role']=='server'][0])")
read -r -d '' CMD <<SH || true
sleep $DELAY
pid=\$(pidof valkey-server); cli=\$(dirname \$(readlink /proc/\$pid/exe))/valkey-cli
for i in 1 2 3; do k=\$(\$cli -h 127.0.0.1 -p 6379 randomkey); echo "key=\$k enc=\$(\$cli -h 127.0.0.1 -p 6379 object encoding "\$k") strlen=\$(\$cli -h 127.0.0.1 -p 6379 strlen "\$k")"; done
echo "dbsize=\$(\$cli -h 127.0.0.1 -p 6379 dbsize)"
\$cli -h 127.0.0.1 -p 6379 info memory | grep -E '^used_memory(_human)?:'
SH
cid=$(aws $P ssm send-command --instance-ids "$IID" --document-name AWS-RunShellScript --comment "pv encck $RUN" \
  --parameters "$(python3 -c 'import json,sys; print(json.dumps({"commands": sys.argv[1].splitlines()}))' "$CMD")" \
  --query Command.CommandId --output text)
while :; do sleep 10
  st=$(aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query Status --output text 2>/dev/null || echo Pending)
  case $st in Success|Failed|Cancelled|TimedOut) break;; esac; done
aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query '[StandardOutputContent,StandardErrorContent]' --output text
