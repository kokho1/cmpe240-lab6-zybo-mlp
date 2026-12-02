# CMPE 240 Lab 6 - program the Zybo Z7-10 and run the app for one design point
#
# Usage (from the lab6_q2 folder, board connected over USB-JTAG, jumper JP5 on JTAG):
#   xsdb run_board.tcl sol1
# Open a serial terminal on the Zybo's COM port at 115200 8N1 first to see the output.

set sol  [lindex $argv 0]
if {$sol eq ""} { set sol sol1 }
set root [file normalize [file dirname [info script]]]

set bit  [file join $root vivado $sol.bit]
set init [file join $root vivado ${sol}_ps7_init.tcl]
set elf  [file join $root vitis_ws_$sol app_$sol build app_$sol.elf]

# fall back to the ps7_init.tcl inside the Vitis platform if Vivado's copy is missing
if {![file exists $init]} {
    set found [glob -nocomplain -directory [file join $root vitis_ws_$sol plat_$sol] -types f */*/ps7_init.tcl */*/*/ps7_init.tcl */*/*/*/ps7_init.tcl]
    set init [lindex $found 0]
}
foreach f [list $bit $init $elf] {
    if {$f eq "" || ![file exists $f]} { puts "ERROR: missing $f"; exit 1 }
}

connect
targets -set -nocase -filter {name =~ "APU*"}
rst -system
after 1000

targets -set -nocase -filter {name =~ "xc7z010*"}
fpga -file $bit

targets -set -nocase -filter {name =~ "APU*"}
source $init
ps7_init
ps7_post_config

targets -set -nocase -filter {name =~ "*Cortex-A9 MPCore #0*"}
rst -processor
dow $elf
con
puts "=== $sol running - see the serial terminal ==="
