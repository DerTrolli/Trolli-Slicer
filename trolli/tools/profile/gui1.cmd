W=$(xt wins | sort -k4 -n | tail -1 | cut -d" " -f1); xt wins; xt place $W 0 0 1600 1000; sleep 2; xt focus $W; sleep 1; shot g1; mark idle1; sleep 8; snap idle1
