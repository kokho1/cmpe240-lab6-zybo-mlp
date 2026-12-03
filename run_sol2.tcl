source [file join [file dirname [info script]] hls_flow.tcl]
run_hls sol2 src/mlp2.cpp src/wrapper.cpp
exit
