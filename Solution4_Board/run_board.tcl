# xsdb run_board.tcl sol1
# Set JP5 to JTAG and open the serial terminal at 115200 8N1.

set sol [lindex $argv 0]
if {$sol eq ""} {
    set sol sol1
}
set root [file normalize [file dirname [info script]]]

set bit  [file join $root vivado $sol.bit]
set init [file join $root vivado ${sol}_ps7_init.tcl]
set elf  [file join $root vitis_ws_$sol app_$sol build app_$sol.elf]

# Some builds keep ps7_init.tcl in the Vitis platform.
if {![file exists $init]} {
    set platform [file join $root vitis_ws_$sol plat_$sol]
    set matches [glob -nocomplain -directory $platform -types f \
        */*/ps7_init.tcl */*/*/ps7_init.tcl */*/*/*/ps7_init.tcl]
    if {[llength $matches] > 0} {
        set init [lindex $matches 0]
    }
}
foreach path [list $bit $init $elf] {
    if {![file exists $path]} {
        puts "ERROR: missing $path"
        exit 1
    }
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
