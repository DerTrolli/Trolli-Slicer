"""Writes the list of what is at the top of the program folder, for windows-installer.nsi:
   windows-installer-list.py <program folder> <list.nsh>"""
import os
import sys

source, out = sys.argv[1], sys.argv[2]
lines, size = [], 0
for name in sorted(os.listdir(source)):
    if "$" in name or '"' in name:
        sys.exit(f"cannot be used in the installer: {name}")
    path = os.path.join(source, name)
    lines.append(f'    {"RMDir /r" if os.path.isdir(path) else "Delete"} "$INSTDIR\\{name}"')
for folder, _, files in os.walk(source):
    size += sum(os.path.getsize(os.path.join(folder, f)) for f in files)
if not lines:
    sys.exit("the program folder is empty")
with open(out, "w", encoding="utf-8-sig", newline="\r\n") as f:
    f.write("!macro REMOVE_PROGRAM\n" + "\n".join(lines) + f"\n!macroend\n!define INSTALL_SIZE {size // 1024}\n")
print(f"{len(lines)} entries, {size / 1048576:.0f} MB")
