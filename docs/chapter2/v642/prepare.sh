#!/bin/bash
# Isolated engineering checkout. Never apply the pilot configuration to the formal checkout.
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
repo=$(git -C "$src" rev-parse --show-toplevel)
work=${1:-"$HOME/TAG_CH2_V642"}
mkdir -p "$work/runs"
cd "$work"
test ! -e runner
git clone --no-checkout "$repo" runner
git -C runner checkout --detach 3c6b39d9528b00b353a60a5ff469a100f7c3b0dc
git -C runner apply --index --unidiff-zero "$src/runner.patch"
test "$(git -C runner write-tree)" = "$(awk '/^tree /{print $2}' "$src/runner.commit")"
sha=$(git -C runner hash-object -t commit -w "$src/runner.commit")
test "$sha" = e7c43a8063079f15439b761a324409acb3cd8127
git -C runner checkout --detach "$sha"
echo "$sha" >batch.sha
cp "$src"/{batch.py,batch_initial.py,compare.py,overlap.py,verify,test_pipeline.py,verify_episode.py} .
python3 -B batch.py test
