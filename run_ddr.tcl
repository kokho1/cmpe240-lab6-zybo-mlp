source [file join [file dirname [info script]] hls_flow.tcl]
run_hls ddr src/mlp1.cpp src/wrapper_ddr.cpp
exit
