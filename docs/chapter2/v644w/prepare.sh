#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
repo=$(git -C "$src" rev-parse --show-toplevel)
work=${1:-"$HOME/TAG_CH2_V644W"}
mkdir -p "$work"/{assets,runs}
cd "$work"
test ! -e runner
git clone --no-checkout "$repo" runner
for stage in initial runner;do
 git -C runner read-tree 4ea92e71acfb46d1d9d45e8a2a1e61324802e492
 git -C runner apply --cached --unidiff-zero "$src/$stage.patch"
 test "$(git -C runner write-tree)" = "$(awk '/^tree /{print $2}' "$src/$stage.commit")"
 sha=$(git -C runner hash-object -t commit -w "$src/$stage.commit")
done
test "$sha" = f7663038e12698ead9d2e85a49002c8c7d94c498
git -C runner checkout --detach "$sha"
git -C runner checkout-index -a
test -z "$(git -C runner status --porcelain)"
echo "$sha" >batch.sha
cp "$src"/{assets.py,resolve,nested.py,geometry.py,verify,testspawn,scene.sha,go,audit.py,terminal.py,compare.py} .
python3 assets.py
bash resolve >resolved
sha256sum -c --quiet scene.sha
python3 nested.py
