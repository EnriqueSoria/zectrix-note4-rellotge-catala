#!/bin/sh
set -eu
cd "$(dirname "$0")"
rev=76f89b09dec420c73a970a7c5bb2fcc61009eba1
mkdir firmware
git clone --branch zectrix --single-branch https://github.com/LitoMore/trmnl-firmware.git firmware
git -C firmware checkout --detach "$rev"
git -C firmware apply ../integration.patch
for dir in docs include src test tools; do
    mkdir -p "firmware/$dir"
    cp "$dir"/* "firmware/$dir/"
done
