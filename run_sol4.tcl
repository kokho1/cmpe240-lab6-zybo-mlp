source [file join [file dirname [info script]] hls_flow.tcl]
run_hls sol4 src/mlp4.cpp src/wrapper.cpp
exit
