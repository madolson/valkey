#!/usr/bin/env bash
# gatestat.sh RUN NAME SECONDS [DELAY]: after DELAY s, perf stat madvise calls and page faults of
# valkey-server on RUN's server for SECONDS. Adapted from kit/bin/srvperf.sh (same SSM/S3 path).
# Writes $BASE/results/$STAGE/perf/RUN/NAME.gstat.txt.
set -euo pipefail
. /home/matolson/perf-valkey/kit/env.sh
RUN=${1:?run}; NAME=${2:?name}; SECS=${3:?seconds}; DELAY=${4:-0}; STAGE=${STAGE:-plan}
P="--profile vph --region us-west-2"
IID=$(python3 -c "import json,sys; d=json.load(open('$HOME/.vph/runs/$RUN/state.json')); print([h['id'] for h in d['hosts'] if h['role']=='server'][0])")
out() { aws $P cloudformation describe-stacks --stack-name vph-infra --query "Stacks[0].Outputs[?OutputKey=='$1'].OutputValue" --output text; }
BUCKET=$(out BucketName); KMS=$(out KmsKeyArn)
KEY=runs/$RUN/logs/pvperf/g-$NAME
read -r -d '' CMD <<SH || true
set -eu
sleep $DELAY
pid=\$(pidof valkey-server)
cd /tmp
perf stat -e syscalls:sys_enter_madvise,page-faults,major-faults -p \$pid -- sleep $SECS 2> pv.gstat.txt || true
aws s3api put-object --bucket $BUCKET --key $KEY/gstat.txt --body pv.gstat.txt --expected-bucket-owner 604284852075 --server-side-encryption aws:kms --ssekms-key-id $KMS > /dev/null
echo done
SH
cid=$(aws $P ssm send-command --instance-ids "$IID" --document-name AWS-RunShellScript \
  --comment "pv gatestat $RUN $NAME" --timeout-seconds 600 \
  --parameters "$(python3 -c 'import json,sys; print(json.dumps({"commands": sys.argv[1].splitlines(), "executionTimeout": ["600"]}))' "$CMD")" \
  --query Command.CommandId --output text)
while :; do
  sleep 5
  st=$(aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query Status --output text 2>/dev/null || echo Pending)
  case $st in Success) break ;; Failed|Cancelled|TimedOut) aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query StandardErrorContent --output text; exit 1 ;; esac
done
D=$BASE/results/$STAGE/perf/$RUN; mkdir -p "$D"
aws $P s3 cp --quiet "s3://$BUCKET/$KEY/gstat.txt" "$D/$NAME.gstat.txt"
cat "$D/$NAME.gstat.txt"
