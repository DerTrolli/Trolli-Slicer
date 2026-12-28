cd ~/lab/build/snapmaker-orca; IMG=ghcr.io/flathub-infra/flatpak-github-actions:gnome-49
mkdir -p check/prof; cp -r snapmaker-orca-linux/resources/profiles/Snapmaker snapmaker-orca-linux/resources/profiles/Snapmaker.json check/prof/ 
grep -n version check/prof/Snapmaker.json | head -1
S=/work/snapmaker-orca-linux
for i in 1 2; do podman run --rm --name orca-prof$i --network=none -v "$PWD":/work -w $S $IMG bash -c "git config --global --add safe.directory \"*\"; flatpak run --version >/dev/null; C=\$(command -v cmake || echo flatpak-run); time cmake -DSUB=$S/submodules/Profiles -DDST=/work/check/prof -DVERSION_STAMP=/tmp/v -P cmake/SyncSnapmakerProfiles.cmake; ls -la /work/check/prof/Snapmaker.json" 2>&1 | tail -6; done
