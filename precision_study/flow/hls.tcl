# HLS stage: csim (5000 images) + csynth + cosim (20) + IP export
# run from runs/<name>:  vitis-run --mode hls --tcl ../../flow/hls.tcl   (PT_FLAGS set by run_all.tcl)
# (start the tool in that folder; a cd inside the session breaks cosim's testbench step)

set root  [file normalize [file join [file dirname [info script]] ..]]
set flags $::env(PT_FLAGS)

open_component -reset hls -flow_target vivado
foreach f {mlp1.cpp activation.cpp wrapper.cpp} {
    add_files $root/src/$f -cflags $flags
}
add_files -tb $root/src/tb_precision.cpp -cflags "$flags -DSWEEP_REPORT_ONLY"
add_files -tb $root/src/x_test.dat
add_files -tb $root/src/y_test.dat
set_top mlp_top
set_part xc7z010clg400-1
create_clock -period 10

csim_design
csynth_design
cosim_design -argv 20
export_design -format ip_catalog
exit
