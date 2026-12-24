#!/bin/bash
# compiles the changed part of the slicing library in a folder of its own and links two test programs: old (0.3.5) and new
S=/run/build/Snapmaker_Orca; B=$S/build_flatpak; O=/work/state/build/Snapmaker_Orca-20/build_flatpak; N=/work/check/stobj; mkdir -p $N; rm -f $N/failed
L=$B/src/libslic3r/CMakeFiles/libslic3r.dir/flags.make
export D="$(grep '^CXX_DEFINES' $L | cut -d= -f2-)" I="$(grep '^CXX_INCLUDES' $L | cut -d= -f2-)" F="$(grep '^CXX_FLAGS' $L | cut -d= -f2-)" S N
cd $B/src/libslic3r
one(){ o=$N/${1//\//_}.o; eval "nice -n 10 c++ $D $I $F -c $S/src/libslic3r/$1 -o $o" 2>$o.txt || { echo "$1" >> $N/failed; echo "failed $1"; grep -m3 "error" $o.txt; }; }
export -f one
grep -qx Fill/Lightning/Layer.cpp /work/check/recompile.txt || echo Fill/Lightning/Layer.cpp >> /work/check/recompile.txt
case ${1:-all} in all) xargs -P 10 -I{} bash -c 'one {}' < /work/check/recompile.txt;; *) for f in "$@"; do echo $f; done | xargs -P 10 -I{} bash -c 'one {}';; esac
eval "c++ $D $I $F -I$S/src -c /work/check/slicemain.cpp -o $N/main_new.o" || exit 1
[ -f $N/failed ] && exit 1
A="$(find $O/deps_src $O/lib $O/src/libslic3r -name '*.a' | grep -v 'liblibslic3r.a') $(ls /app/lib64/*.a /app/lib/*.a | grep -v 'opencv\|libqhullstatic\.a\|glfw\|GLEW\|cobalt')"
cp $O/src/libslic3r/liblibslic3r.a $N/new.a
ar t $N/new.a > $N/members.txt
while read f; do b=$(basename $f).o; [ $(grep -cx "$b" $N/members.txt) = 1 ] || echo "member $b: $(grep -cx "$b" $N/members.txt) times"; while ar t $N/new.a | grep -qx "$b"; do ar d $N/new.a $b; done; done < /work/check/recompile.txt
ln_(){ LC_ALL=C c++ -no-pie $1 -Wl,--start-group $2 $A -Wl,--end-group -Wl,--gc-sections -fuse-ld=bfd -lpthread -lz -ldl -lssl -lcrypto -lpng -ljpeg -lfreetype -lfontconfig -o $3 2>&1 | grep -v warning | tail -5; }
ln_ "$N/main_new.o $(sed 's|/|_|g;s|^|'$N'/|;s|$|.o|' /work/check/recompile.txt | tr '\n' ' ')" $N/new.a $N/slice_new
ls -la $N/slice_new
