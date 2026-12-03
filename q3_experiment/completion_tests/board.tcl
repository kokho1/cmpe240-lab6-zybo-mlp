set here [file dirname [file normalize [info script]]]
set lab [file normalize [file join $::env(USERPROFILE) Downloads lab6_source_files lab6_q2 lab6_q2]]
set mode [lindex $argv 0]
if {$mode ni {flush_off flush_on continuous spaced interrupt}} {error "Unknown test mode"}
set sol [expr {$mode eq "lite" ? "sol1" : "ddr"}]
set elf [file join $here $mode.elf]
set bit [file join $lab vivado $sol.bit]
set init [file join $lab vivado ${sol}_ps7_init.tcl]
foreach f [list $bit $init $elf] {if {![file isfile $f]} {error "Missing $f"}}
puts "Loading $bit and $elf using $init"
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
exit

