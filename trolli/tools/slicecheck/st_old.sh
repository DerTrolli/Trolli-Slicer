#!/bin/bash
# compiles the changed part of the slicing library in a folder of its own and links two test programs: old (0.3.5) and new
S=/run/build/Snapmaker_Orca; B=$S/build_flatpak; O=/work/state/build/Snapmaker_Orca-20/build_flatpak; N=/work/check/stobj; mkdir -p $N; rm -f $N/failed
L=$B/src/libslic3r/CMakeFiles/libslic3r.dir/flags.make
export D="$(grep '^CXX_DEFINES' $L | cut -d= -f2-)" I="$(grep '^CXX_INCLUDES' $L | cut -d= -f2-)" F="$(grep '^CXX_FLAGS' $L | cut -d= -f2-)" S N
cd $B/src/libslic3r
eval "c++ $D $I $F -I$S/src -c /work/check/slicemain.cpp -o $N/main_old.o" || exit 1
A="$(find $O/deps_src $O/lib $O/src/libslic3r -name '*.a' | grep -v 'liblibslic3r.a') $(ls /app/lib64/*.a /app/lib/*.a | grep -v 'opencv\|libqhullstatic\.a\|glfw\|GLEW\|cobalt')"
ln_(){ LC_ALL=C c++ -no-pie $1 -Wl,--start-group $2 $A -Wl,--end-group -Wl,--gc-sections -fuse-ld=bfd -lpthread -lz -ldl -lssl -lcrypto -lpng -ljpeg -lfreetype -lfontconfig -o $3 2>&1 | grep -v warning | tail -5; }
ln_ "$N/main_old.o" $O/src/libslic3r/liblibslic3r.a $N/slice_old; ls -la $N/slice_old
