cd ~/lab/build/snapmaker-orca
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run38-0.4.0.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run38-0.4.0.log | cut -c1-400 | head -30
grep -qE " error: |undefined reference" build-run38-0.4.0.log && exit 1
bash slicetest/slice38.sh
