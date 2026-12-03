# vivado -mode batch -source vivado/build_hw.tcl -tclargs sol1

if {[llength $argv] < 1} {
    puts "ERROR: give the solution name, e.g. -tclargs sol1"
    exit 1
}
set sol [lindex $argv 0]
set root [file normalize [file join [file dirname [info script]] ..]]
set ipdir [file join $root $sol hls impl ip]
set project_dir [file join $root vivado hw_$sol]
set report_dir [file join $root reports]
file mkdir $report_dir

if {![file exists [file join $ipdir component.xml]]} {
    puts "ERROR: no exported IP in $ipdir - run run_$sol.tcl in Vitis HLS first"
    exit 1
}

set_param board.repoPaths [list [file join $root board_files]]
create_project hw_$sol $project_dir -part xc7z010clg400-1 -force

set board_part [lindex [lsort [get_board_parts -quiet *zybo-z7-10*]] end]
if {$board_part eq ""} {
    puts "ERROR: Zybo Z7-10 board files not installed."
    puts "       Install them from Digilent (vivado-boards) or the Vivado board store, then re-run."
    exit 1
}
set_property board_part $board_part [current_project]
puts "Using board part: $board_part"

set_property ip_repo_paths [list $ipdir] [current_project]
update_ip_catalog

create_bd_design design_1

# The board preset configures DDR and UART.
create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7:5.5 ps7
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
    -config {make_external "FIXED_IO, DDR" apply_board_preset "1" Master "Disable" Slave "Disable"} \
    [get_bd_cells ps7]

# 100 MHz matches the 10 ns HLS clock.
set_property -dict [list \
    CONFIG.PCW_USE_M_AXI_GP0 {1} \
    CONFIG.PCW_EN_CLK0_PORT {1} \
    CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ {100} \
] [get_bd_cells ps7]

set ipdef [lindex [get_ipdefs -filter {NAME == mlp_top}] 0]
if {$ipdef eq ""} {
    puts "ERROR: mlp_top IP not found in $ipdir"
    exit 1
}
create_bd_cell -type ip -vlnv [get_property VLNV $ipdef] mlp_top_0

if {$sol eq "ddr"} {
    source [file join $root vivado connect_ddr.tcl]
} else {
    # The ARM controls the MLP through GP0.
    apply_bd_automation -rule xilinx.com:bd_rule:axi4 \
        -config {Master "/ps7/M_AXI_GP0" Clk "Auto"} \
        [get_bd_intf_pins mlp_top_0/s_axi_CTRL]
}

# The ARM app uses this base address.
assign_bd_address
set seg [get_bd_addr_segs -quiet ps7/Data/SEG_mlp_top_0_*]
if {$seg eq ""} {
    puts "ERROR: address segment for mlp_top_0 not found"
    exit 1
}
set_property range  64K        $seg
set_property offset 0x43C00000 $seg
puts "mlp_top_0 at [get_property offset $seg]"

validate_bd_design
save_bd_design

make_wrapper -files [get_files design_1.bd] -top
set wrapper [glob -nocomplain [file join $project_dir hw_$sol.gen sources_1 bd design_1 hdl design_1_wrapper.v]]
if {$wrapper eq ""} {
    set wrapper [glob [file join $project_dir hw_$sol.srcs sources_1 bd design_1 hdl design_1_wrapper.v]]
}
add_files -norecurse $wrapper
set_property top design_1_wrapper [current_fileset]
update_compile_order -fileset sources_1

launch_runs synth_1 -jobs 4
wait_on_run synth_1
if {[get_property PROGRESS [get_runs synth_1]] ne "100%"} {
    puts "ERROR: synthesis failed"
    exit 1
}

launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} {
    puts "ERROR: implementation failed"
    exit 1
}

open_run impl_1
report_utilization                -file [file join $report_dir ${sol}_utilization.rpt]
report_utilization -hierarchical  -file [file join $report_dir ${sol}_utilization_hier.rpt]
report_timing_summary -max_paths 10 -file [file join $report_dir ${sol}_timing.rpt]

set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
puts "=== $sol: WNS = $wns ns ==="

write_hw_platform -fixed -include_bit -force [file join $root vivado $sol.xsa]
file copy -force [file join $project_dir hw_$sol.runs impl_1 design_1_wrapper.bit] [file join $root vivado $sol.bit]

set ps7init [glob -nocomplain [file join $project_dir hw_$sol.gen sources_1 bd design_1 ip design_1_ps7_0 ps7_init.tcl]]
if {$ps7init ne ""} {
    file copy -force $ps7init [file join $root vivado ${sol}_ps7_init.tcl]
}

puts "=== $sol done: vivado/$sol.xsa, vivado/$sol.bit, reports/${sol}_*.rpt ==="
exit
