#!/bin/bash
# next.sh <new tag> <tag before>: build wp/flame, keep it, original tests, slice the 58 projects, compare
cd $HOME/lab/build/snapmaker-orca; n=$1; o=$2
r=$(./wp.sh build flame); echo "$r" | cut -c1-250 | tail -30; echo "$r" | grep -q "^exit 0" || { echo FAILED; exit 1; }
./flame/step.sh keep $n > /dev/null
r=$(./wp.sh build flame trolli_print_tests); echo "$r" | grep "^exit"; cp wp/flame/build_flatpak/trolli_tests/trolli_print_tests flame/bin/pt-$n; ./flame/tests.sh $n; grep -E "^FAILED|failed:|test cases|^exit" flame/tests.$n.txt
./flame/step.sh slice $n > flame/step/$n.txt; grep -v "exit 0" flame/step/$n.txt; ./flame/step.sh cmp $o $n; S="$(cat flame/sup.list)"; ./flame/step.sh slice $n "$S" | grep -v "exit 0"; ./flame/step.sh cmp $o $n "$S"; echo ALLDONE
