set sol sol1
if {$argc == 1} { set sol [lindex $argv 0] }
if {$argc > 1 || $sol ni {sol1 sol2 sol3 sol4}} {
    puts stderr "Usage: xtclsh build_point.tcl sol1|sol2|sol3|sol4"
    exit 1
}
cd [file dirname [file normalize [info script]]]
if {[catch {
    file mkdir logs
    puts "Running HLS for $sol"
    exec vitis-run --mode hls --tcl run_${sol}.tcl >@ stdout 2>@1
    puts "Building the Vivado hardware"
    exec vivado -mode batch -source vivado/build_hw.tcl -tclargs $sol \
        -log logs/vivado_${sol}.log -journal logs/vivado_${sol}.jou >@ stdout 2>@1
    puts "Building the ARM application"
    exec vitis -s sw/build_sw.py $sol >@ stdout 2>@1
} message]} {
    puts stderr "$sol build failed: $message"
    exit 1
}
puts "To run on the board: xsdb run_board.tcl $sol"
