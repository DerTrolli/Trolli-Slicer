#!/bin/bash
# inside flatpak build: compiler check of the changed files + run of the two header tests (nothing is installed)
S=/run/build/Snapmaker_Orca; B=$S/build_flatpak
one(){ D=$(grep '^CXX_DEFINES' $1 | cut -d= -f2-); I=$(grep '^CXX_INCLUDES' $1 | cut -d= -f2-); F=$(grep '^CXX_FLAGS' $1 | cut -d= -f2-)
  cd $2; eval "nice -n 10 c++ $D $I $F -fsyntax-only $3" > /work/check/$(basename $3).txt 2>&1; echo "$(basename $3): exit $?, errors $(grep -c 'error' /work/check/$(basename $3).txt)"; }
L=$(find $B/src/libslic3r/CMakeFiles -name flags.make | xargs grep -l CXX_DEFINES | grep "/libslic3r.dir/"); echo "$L"
for f in GCode.cpp PrintObjectSlice.cpp Print.cpp; do one $L $B/src/libslic3r $S/src/libslic3r/$f & done; wait
find $B -name "liblibslic3r*.a" -o -name "libCatch2*" -o -name "libclipper*.a" | head
ls $B/tests 2>/dev/null | head -3
