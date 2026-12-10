#!/usr/bin/env bash
# ssmload.sh RUN OUTDIR MODE FILLVARIANT LOADS VARIANTS... (env PROFILE=1 for a profiled load)
# Sends gen_z.py and hostload.sh to RUN's server over SSM, runs it, fetches /tmp/zg/out to OUTDIR.
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd); . /home/matolson/perf-valkey/kit/env.sh
RUN=$1 OUT=$2; shift 2
P="--profile vph --region us-west-2"
IID=$(python3 -c "import json; d=json.load(open('$HOME/.vph/runs/$RUN/state.json')); print([h['id'] for h in d['hosts'] if h['role']=='server'][0])")
out() { aws $P cloudformation describe-stacks --stack-name vph-infra --query "Stacks[0].Outputs[?OutputKey=='$1'].OutputValue" --output text; }
BUCKET=$(out BucketName); KMS=$(out KmsKeyArn)
KEY=runs/$RUN/logs/pvload/$(date +%H%M%S)
G=$(gzip -9c $H/gen_z.py | base64 -w0); S=$(gzip -9c $H/hostload.sh | base64 -w0)
read -r -d '' CMD <<SH || true
set -eu
rm -rf /tmp/zg/out; mkdir -p /tmp/zg/a /tmp/zg/out
echo $G | base64 -d | gunzip > /tmp/zg/gen_z.py
echo $S | base64 -d | gunzip > /tmp/zg/hostload.sh
rc=0; PROFILE=${PROFILE:-0} bash /tmp/zg/hostload.sh $* > /tmp/zg/out/host.log 2>&1 || rc=\$?
tar -C /tmp/zg -czf /tmp/zg-out.tgz out
aws s3api put-object --bucket $BUCKET --key $KEY/out.tgz --body /tmp/zg-out.tgz --expected-bucket-owner 604284852075 --server-side-encryption aws:kms --ssekms-key-id $KMS > /dev/null
echo rc=\$rc
exit \$rc
SH
cid=$(aws $P ssm send-command --instance-ids "$IID" --document-name AWS-RunShellScript \
  --comment "pv load $RUN" --timeout-seconds 600 \
  --parameters "$(python3 -c 'import json,sys; print(json.dumps({"commands": sys.argv[1].splitlines(), "executionTimeout": ["3600"]}))' "$CMD")" \
  --query Command.CommandId --output text)
echo "ssm $cid"
while :; do
  sleep 10
  st=$(aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query Status --output text 2>/dev/null || echo Pending)
  case $st in Success|Failed|Cancelled|TimedOut) break ;; esac
done
echo "status $st"
mkdir -p "$OUT"
aws $P s3 cp --quiet "s3://$BUCKET/$KEY/out.tgz" "$OUT/out.tgz" && tar -C "$OUT" -xzf "$OUT/out.tgz" && rm "$OUT/out.tgz"
[ "$st" = Success ] || { aws $P ssm get-command-invocation --command-id "$cid" --instance-id "$IID" --query '[StandardOutputContent,StandardErrorContent]' --output text | tail -20; exit 1; }
