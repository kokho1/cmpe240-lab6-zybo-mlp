open_component -reset ddr -flow_target vivado

add_files src/mlp1.cpp
add_files src/activation.cpp
add_files src/wrapper_ddr.cpp

add_files -tb src/tb_mlp.cpp
add_files -tb src/x_test.dat
add_files -tb src/y_test.dat

set_top mlp_top
set_part {xc7z010clg400-1}
create_clock -period 10

csim_design
csynth_design
cosim_design -argv "20"
export_design -format ip_catalog

exit
