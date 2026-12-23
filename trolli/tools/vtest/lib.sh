# click with a real press/release and short waits (a bare `xdotool click` is too fast for Orca's custom buttons)
clk(){ xdotool mousemove "$1" "$2"; sleep 0.3; xdotool mousedown 1; sleep 0.25; xdotool mouseup 1; }
