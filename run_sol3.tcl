source [file join [file dirname [info script]] hls_flow.tcl]
run_hls sol3 src/mlp3.cpp src/wrapper.cpp
exit
