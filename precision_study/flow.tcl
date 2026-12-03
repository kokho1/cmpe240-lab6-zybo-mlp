# One design point through the whole flow: HLS -> golden -> Vivado -> Vitis (-> board)
#
#   xtclsh flow.tcl <name> "<flags>" [hls|board]
#   xtclsh flow.tcl board <name>
#   xtclsh flow.tcl app <name> [xsa]      program only: sw/src/main.c on an existing XSA
#                                         e.g.  xtclsh flow.tcl app w8 vivado/mlp_w8.xsa
#
#   e.g.  xtclsh flow.tcl act9 "-DACT_W=9 -DACT_IN_W=9"
#         xtclsh flow.tcl w6   "-DW1_W=6 -DW2_W=6" hls
#   hls   = stop after HLS (csim accuracy + synthesis report)
#   board = after the build, program the Zybo and run (serial terminal open first)
# Stage scripts are in flow/ and can be run alone. Results and logs: runs/<name>/
# (xtclsh = C:\Xilinx\2025.1\Vivado\bin\xtclsh.bat)

set root [file normalize [file dirname [info script]]]
set bin  [expr {[info exists env(XILINX_VIVADO)] ? [file dirname [file normalize $env(XILINX_VIVADO)]] : "C:/Xilinx/2025.1"}]   ;# from settings64.bat
cd $root

proc grab {pat log} {
    set h [open $log]; set lines [split [read $h] \n]; close $h
    return "   [lsearch -inline -glob $lines "${pat}*"]"   ;# first match = csim (5000 images)
}

proc stage {title log args} {
    puts "== $title"
    set t [clock seconds]
    if {[catch {exec cmd /c {*}$args > $log 2>@1} err]} {
        error "$title failed: $err (see $log)"
    }
    puts "   done in [expr {([clock seconds]-$t)/60}] min"
}

if {![regexp {^[A-Za-z]\w*$} [lindex $argv 0]]} {
    puts "usage: xtclsh flow.tcl <name> \"<flags>\" \[hls|board\]  |  board <name>  |  app <name> \[xsa\]"
    exit 1
}

if {[lindex $argv 0] eq "board"} {
    set name [lindex $argv 1]
    exec cmd /c $bin/Vitis/bin/xsdb.bat flow/board.tcl $name >@ stdout 2>@ stderr
    exit
}

# program only: current sw/src/main.c on existing hardware (XSA), no HLS/Vivado
if {[lindex $argv 0] eq "app"} {
    lassign $argv - name xsa
    set run [file join $root runs $name]
    file mkdir $run/sw
    if {$xsa ne ""} { file copy -force $xsa $run/$name.xsa }
    exec cmd /c $bin/Vivado/bin/xtclsh.bat flow/golden.tcl $name     ;# main.c + test_data.h
    file delete -force $run/app.elf
    stage "Vitis platform + app ($name)" $run/sw.log $bin/Vitis/bin/vitis.bat -s [file join $root .. sw build_sw.py] precision $name
    if {![file exists $run/app.elf]} { error "no app.elf, see $run/sw.log" }
    puts "built. open the terminal (115200), then:  xtclsh flow.tcl board $name"
    exit
}

set name  [lindex $argv 0]
set rest  [lrange $argv 1 end]
set mode  [expr {[lindex $rest end] in {hls board} ? [lindex $rest end] : ""}]
if {$mode ne ""} { set rest [lrange $rest 0 end-1] }
set flags [string trim [join $rest] {" }]   ;# flags may arrive quoted or split by cmd
set run   [file join $root runs $name]
file mkdir $run

set env(PT_FLAGS) $flags
cd $run
stage "HLS  ($flags)" $run/hls.log    $bin/Vitis/bin/vitis-run.bat --mode hls --tcl $root/flow/hls.tcl
cd $root
puts [grab Accuracy: $run/hls.log]
if {$mode eq "hls"} { puts "stopped after HLS (reports in $run/hls/hls/syn/report)"; exit }

stage "golden predictions"   $run/golden.log $bin/Vivado/bin/xtclsh.bat flow/golden.tcl $name
stage "Vivado"               $run/vivado.log $bin/Vivado/bin/vivado.bat -mode batch -nojournal \
                                             -log $run/vivado_run.log -source flow/vivado.tcl -tclargs $name
puts [grab "$name WNS" $run/vivado.log]
file delete -force $run/app.elf
stage "Vitis platform + app" $run/sw.log     $bin/Vitis/bin/vitis.bat -s [file join $root .. sw build_sw.py] precision $name
if {![file exists $run/app.elf]} { error "no app.elf, see $run/sw.log" }

if {$mode eq "board"} {
    stage "board" $run/board.log $bin/Vitis/bin/xsdb.bat flow/board.tcl $name
} else {
    puts "built. open the terminal (115200), then:  xtclsh flow.tcl board $name"
}
