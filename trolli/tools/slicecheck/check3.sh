#!/bin/bash
S=/run/build/Snapmaker_Orca; B=$S/build_flatpak; O=/work/state/build/Snapmaker_Orca-20/build_flatpak
L=$B/src/libslic3r/CMakeFiles/libslic3r.dir/flags.make
D=$(grep '^CXX_DEFINES' $L | cut -d= -f2-); I=$(grep '^CXX_INCLUDES' $L | cut -d= -f2-); F=$(grep '^CXX_FLAGS' $L | cut -d= -f2-)
M=$S/trolli/tools/tests/native/mini_catch; T=$S/tests/libslic3r; mkdir -p /tmp/o; cd $B/src/libslic3r
c(){ eval "c++ $D $I $F -I$M -I$S/src -c $1 -o /tmp/o/$2.o" 2>/tmp/o/$2.txt; r=$?; [ $r = 0 ] || { echo "compile $2 failed"; grep -m8 error /tmp/o/$2.txt; }; }
c $T/test_mixed_gradient.cpp mg & c $T/test_local_z_loop_pieces.cpp lp & c /work/check/surf_test.cpp st & ls $M $M/.. ; wait
A="$(find $O/deps_src $O/lib $O/src/libslic3r -name '*.a') $(ls /app/lib64/*.a /app/lib/*.a | grep -v 'opencv\|glfw\|GLEW\|cobalt')"
MAINS=$(ls $M/../*main*.cpp $M/*main*.cpp $M/catch2/*.cpp 2>/dev/null | head -1); [ -n "$MAINS" ] && c $MAINS main
TBB=/app/lib64/libtbb.a
for t in mg lp st; do m=/tmp/o/main.o; [ $t = st ] && m=
  link(){ LC_ALL=C c++ -no-pie /tmp/o/$t.o $m $1 -Wl,--start-group $A -Wl,--end-group -Wl,--gc-sections -fuse-ld=bfd -lpthread -lz -ldl -lssl -lcrypto -lpng -ljpeg -lfreetype -lfontconfig $2 -o /tmp/o/$t; }
  # everything that the test does not call gets a placeholder that stops the program
  link "" "-Wl,--no-demangle" 2>&1 | grep -o "undefined reference to \`[^']*'" | sed "s/.*\`//;s/'//" | sort -u > /tmp/o/$t.und
  { echo '.text'; while read y; do echo ".globl \"$y\""; echo "\"$y\":"; done < /tmp/o/$t.und; echo 'ud2'; echo '.section .note.GNU-stack,"",@progbits'; } > /tmp/o/$t.stub.s
  c++ -c /tmp/o/$t.stub.s -o /tmp/o/$t.stub.o
  link /tmp/o/$t.stub.o > /tmp/o/$t.ld 2>&1 || { echo "link $t failed"; tail -4 /tmp/o/$t.ld | cut -c1-300; }
  echo "$t: $(wc -l < /tmp/o/$t.und) placeholders: $(c++filt < /tmp/o/$t.und | head -5 | cut -c1-60 | tr "\n" ";")"
done
for t in lp st; do echo "== $t"; timeout 60 /tmp/o/$t 2>&1 | tail -25; echo "exit ${PIPESTATUS[0]}"; done
