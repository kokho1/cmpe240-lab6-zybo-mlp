
set root [file normalize [file join [file dirname [info script]] ..]]
set name [lindex $argv 0]
set run  [file join $root runs $name]

if {[file isfile $run/board.bit]} {
    set bit $run/board.bit
    set init $run/ps7_init.tcl
} else {
    set bit [lindex [glob $run/ws/plat/hw/*.bit] 0]
    set init $run/ws/plat/hw/ps7_init.tcl
}
set elf  $run/app.elf

connect
targets -set -filter {name =~ "APU*"}
rst -system
after 1000
targets -set -filter {name =~ "xc7z010*"}
fpga -file $bit
targets -set -filter {name =~ "APU*"}
source $init
ps7_init
ps7_post_config
targets -set -filter {name =~ "*Cortex-A9 MPCore #0*"}
rst -processor
dow $elf
con
puts "$name running, results on the serial terminal"
