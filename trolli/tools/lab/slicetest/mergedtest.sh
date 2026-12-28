#!/usr/bin/env bash
# waits for the build of wp/merged, then slices: options off against 0.4.0, and new combinations
cd ~/lab/build/snapmaker-orca/slicetest
until grep -q "test cases" ../wp/merged.run || grep -qE "^exit [1-9]" ../wp/merged.run; do sleep 10; done
grep -qE "^exit [1-9]" ../wp/merged.run && { echo BUILD FAILED; cat ../wp/merged.run; exit 1; }
tail -4 ../wp/merged.run
./regress.sh merged x-plain f-supp base x-lying x-flat k-base k-x-lying k-own k-3lay k-1wall h-1wall h-arachne h-solid k-benchyp k-benchy f-one mybenchies
echo "== options on"
echo tops-base-a7 speed-base speed-mybenchies walls-all-mybenchies walls-all-k-own body-base8 bridge-chkx bridge-win-a bridge-mybenchies-c tower-b1mixz tower-bcross profiles-k1cmix all-base all-mybenchies all-win all-kbenchyp | xargs -n1 -P3 ../wp.sh slice merged
