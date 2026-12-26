#!/bin/bash
# last.sh <tag>: the final check of a version, on the server
cd $HOME/lab/build/snapmaker-orca; t=$1; O=flame/step; R=flame/last-$t; mkdir -p $R
L="$(sed -n 's/^L="\(.*\)"/\1/p' flame/step.sh)"; S="$(cat flame/sup.list)"; E="$(tr '\n' ' ' < flame/ext.list)"; A="$L $S $E"
./wp.sh build flame trolli_gradient_tests | grep exit; ./wp.sh test flame > $R/tests.txt 2>&1; tail -4 $R/tests.txt
echo "== against 0.5.0"; M=; for p in $A; do ls $O/050/$p/*.gcode.full >/dev/null 2>&1 || M="$M $p"; done; ./flame/step.sh slice 050 "$M" > $R/050.txt
./flame/step.sh cmp 050 $t "$A" | tee $R/cmp050.txt
echo "== a second time"; ./flame/step2.sh slice $t "$A" > $R/again.txt; ./flame/step1.sh slice1 $t -c1 "$A" > $R/one.txt
for r in again c1; do rm -rf $O/$t-$r; mkdir $O/$t-$r; for p in $A; do ln -s ../$t/$p-$r $O/$t-$r/$p; done; echo "-- $r"; ./flame/step.sh cmp $t $t-$r "$A" | grep -v "files 0 0"; done
echo "== checks of the G-code"; cd slicetest; F=; for p in mybenchies base k-base k-benchyp x-lying x-flat x-plain f-supp h-arachne h-solid tops-shapes tower-byobj zshift-shapes-raft bridge-chkw3 body-xl8 fl-bigtree; do F="$F ../flame/step/$t/$p/plate_1.gcode"; done
for v in 050 $t; do nice podman run --rm --network=none --cpus=8 --memory=8g -v $HOME/lab/build/snapmaker-orca:/r -w /r/slicetest ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash -c "for f in ${F//\/$t\//\/$v\/}; do ./gcheck \$f; done" > ../$R/gcheck-$v.txt 2>&1; done; diff ../$R/gcheck-050.txt ../$R/gcheck-$t.txt | head -60; wc -l ../$R/gcheck-$t.txt; echo LASTDONE
