# Vivado stage: PS7 + mlp_top on M_AXI_GP0, bitstream, reports, XSA
# vivado -mode batch -source flow/vivado.tcl -tclargs <name>

set root [file normalize [file join [file dirname [info script]] ..]]
set name [lindex $argv 0]
set run  [file join $root runs $name]

set_param board.repoPaths [list $root/board_files]
create_project hw $run/vivado -part xc7z010clg400-1 -force
set_property board_part [lindex [lsort [get_board_parts *zybo-z7-10*]] end] [current_project]
set_property ip_repo_paths $run/hls/hls/impl/ip [current_project]
update_ip_catalog

create_bd_design design_1
create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7:5.5 ps7
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
    -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} [get_bd_cells ps7]
set_property -dict {CONFIG.PCW_USE_M_AXI_GP0 1 CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ 100} [get_bd_cells ps7]

create_bd_cell -type ip -vlnv [get_ipdefs -filter {NAME == mlp_top}] mlp_top_0
apply_bd_automation -rule xilinx.com:bd_rule:axi4 -config {Master "/ps7/M_AXI_GP0" Clk "Auto"} \
    [get_bd_intf_pins mlp_top_0/s_axi_CTRL]
assign_bd_address
set_property offset 0x43C00000 [get_bd_addr_segs ps7/Data/SEG_mlp_top_0_*]   ;# MLP_BASE in main.c
set_property range 64K         [get_bd_addr_segs ps7/Data/SEG_mlp_top_0_*]
validate_bd_design
save_bd_design

make_wrapper -files [get_files design_1.bd] -top -import
set_property top design_1_wrapper [current_fileset]

launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} { error "implementation failed" }

open_run impl_1
report_utilization -file $run/utilization.rpt
report_utilization -hierarchical -hierarchical_depth 3 -file $run/utilization_hier.rpt
report_timing_summary -max_paths 10 -file $run/timing.rpt
puts "$name WNS = [get_property SLACK [get_timing_paths -setup]] ns"

write_hw_platform -fixed -include_bit -force $run/$name.xsa
