#!/bin/bash
# runs inside: flatpak build (deps in /app, sources in /run/build/Snapmaker_Orca)
S=/run/build/Snapmaker_Orca; B=$S/build_flatpak/src
one(){ # flags.make workdir file
  D=$(grep '^CXX_DEFINES' $1 | cut -d= -f2-); I=$(grep '^CXX_INCLUDES' $1 | cut -d= -f2-); F=$(grep '^CXX_FLAGS' $1 | cut -d= -f2-)
  cd $2; eval "nice -n 10 c++ $D $I $F -fsyntax-only $3" > /work/check/$(basename $3).txt 2>&1; echo "$(basename $3): exit $?, errors $(grep -c 'error' /work/check/$(basename $3).txt)"; }
G=$B/slic3r/CMakeFiles/libslic3r_gui.dir/flags.make
one $G $B/slic3r $S/src/slic3r/GUI/MixedFilamentDialog.cpp &
one $G $B/slic3r $S/src/slic3r/GUI/InstanceCheck.cpp &
one $B/CMakeFiles/Snapmaker_Orca.dir/flags.make $B $S/src/Snapmaker_Orca.cpp &
wait
cat > /tmp/t.cpp <<'E'
#include "libslic3r/FileUri.hpp"
#include <dbus/dbus.h>
#include <cstdio>
using Slic3r::path_from_file_uri;
int bad=0; void eq(const char*a,const char*b){ if(path_from_file_uri(a)!=b){bad++;printf("BAD %s -> %s\n",a,path_from_file_uri(a).c_str());} }
int main(){
 eq("file:///home/me/New%20Folder/Cube%2020%20mm.3mf","/home/me/New Folder/Cube 20 mm.3mf"); eq("FILE:///tmp/a.stl","/tmp/a.stl"); eq("file://localhost/tmp/a.stl","/tmp/a.stl");
 eq("file:///tmp/W%C3%BCrfel.3mf","/tmp/W\xC3\xBCrfel.3mf"); eq("file:///tmp/100%25.3mf","/tmp/100%.3mf"); eq("file:///tmp/50%.3mf","/tmp/50%.3mf"); eq("file:///tmp/50%2","/tmp/50%2");
 for(auto t:{"","file://","/home/me/100%25.3mf","cube.3mf","file://nas/share/a.3mf","file:///tmp/a%00.3mf"}) eq(t,t);
 printf("paths: %d wrong\nold bus name valid: %d\nnew bus name valid: %d\n",bad,dbus_validate_interface("com.snapmaker.snapmaker-orca.InstanceCheck.Object12345",0),dbus_validate_interface("io.github.Snapmaker.Snapmaker_Orca.InstanceCheck.Object12345",0));
 return bad; }
E
c++ -std=c++17 -I$S/src $(pkg-config --cflags dbus-1) /tmp/t.cpp -o /tmp/t $(pkg-config --libs dbus-1) && /tmp/t
