source [file join [file dirname [info script]] hls_flow.tcl]
run_hls sol1 src/mlp1.cpp src/wrapper.cpp
exit
